#pragma once
#include <boss.hpp>
#include <element/boss_solver.hpp>
#include <limits>
#include <new>
#include <stdexcept>
#include <string>

//bx261211: Export-only JSON writer. Keep legacy Context/savejson/loadjson unchanged.
// The DOM uses flat dotted keys and stores exported scalar values as JSON strings.
// std::string span appends avoid the repeated large BOSS::String buffer copies.
namespace BOSS
{
    namespace JsonExport
    {
        inline void AppendQuoted(std::string& output, const char* text, std::size_t length)
        {
            static const char Hex[] = "0123456789abcdef";
            output.push_back('"');
            std::size_t span = 0;
            for(std::size_t i = 0; i < length; ++i)
            {
                const unsigned char c = static_cast<unsigned char>(text[i]);
                if(c != '"' && c != '\\' && c >= 0x20) continue;
                output.append(text + span, i - span);
                switch(c)
                {
                case '"': output.append("\\\""); break;
                case '\\': output.append("\\\\"); break;
                case '\b': output.append("\\b"); break;
                case '\f': output.append("\\f"); break;
                case '\n': output.append("\\n"); break;
                case '\r': output.append("\\r"); break;
                case '\t': output.append("\\t"); break;
                default:
                    output.append("\\u00");
                    output.push_back(Hex[c >> 4]);
                    output.push_back(Hex[c & 0x0f]);
                    break;
                }
                span = i + 1;
            }
            output.append(text + span, length - span);
            output.push_back('"');
        }

        //bx261211: One public DOM-chain traversal; no Context copy or indexed tree walk.
        // domNameD includes "d.". Allocation/size errors are handled by the GLUE caller.
        inline bool SerializeDom(const String& domNameD, std::string& output)
        {
            output.clear();
            if(domNameD.Left(2) != "d." || domNameD.Length() <= 2 || domNameD.Right(1) == ".")
                return false;

            const String prefix = domNameD.Offset(2) + '.';
            const sint32 prefixLength = prefix.Length();
            output.reserve(65536);
            output.append("{\r\n");
            bool first = true;
            Solver::FindVariables("d", [&](const String& variable, const SolverChainPair* pair)
            {
                if(!pair || variable.Length() < prefixLength ||
                    String::Compare(variable, prefix, prefixLength)) return;
                const Solver* target = pair->target();
                if(!target) return;

                const String value = target->result().ToText(false, false);
                if(!first) output.append(",\r\n");
                first = false;
                output.push_back('\t');
                AppendQuoted(output, static_cast<chars>(variable) + prefixLength,
                    static_cast<std::size_t>(variable.Length() - prefixLength));
                output.push_back(':');
                AppendQuoted(output, value, static_cast<std::size_t>(value.Length()));
                if(output.size() > static_cast<std::size_t>((std::numeric_limits<sint32>::max)()) - 5)
                    throw std::length_error("JSON export exceeds asset size range");
            });
            if(!first) output.append("\r\n");
            output.append("}\r\n");
            return true;
        }
    }
}

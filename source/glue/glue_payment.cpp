#include <boss.hpp>
#include "glue_payment.hpp"
#include <service/boss_zaywidget.hpp>
#include <platform/boss_platform.hpp>
#include <chrono>
#include <string>

ZAY_DECLARE_GLUE_CLASS("payment", GluePayment)

namespace
{
    // VAN 공통 인터페이스. 주소/포트 및 전문 규격은 어댑터 내부에서만 관리한다.
    // UI 스레드에서만 State를 읽고 쓰며, Tasking은 소켓과 응답 버퍼를 독점한다.
    enum PaymentStatus
    {
        PS_NotSent = -1,
        PS_Unknown = -2,
        PS_AgentError = -3,
        PS_Pending = 0,
        PS_Approved = 1
    };

    struct PaymentResult
    {
        sint32 status = PS_NotSent;
        std::string error;
        std::string response_code;
        std::string agent_code;
        std::string transaction_type;
        std::string transaction_method;
        std::string terminal_id;
        std::string approval_date;
        std::string approval_number;
        std::string unique_no;
        std::string amount;
        std::string installment;
        sint32 received_bytes = 0;
    };

    std::string Text(const String& value)
    {
        return std::string((chars) value, value.Length());
    }

    std::string Field(const std::string& data, size_t offset, size_t width)
    {
        if(data.size() < offset + width)
            return std::string();
        const std::string Value = data.substr(offset, width);
        // DAOU의 필드는 공백 또는 NUL로 패딩될 수 있다. 바이트 위치는 그대로 유지한다.
        const size_t Begin = Value.find_first_not_of(" \0", 0, 2);
        if(Begin == std::string::npos)
            return std::string();
        return Value.substr(Begin, Value.find_last_not_of(" \0", std::string::npos, 2) - Begin + 1);
    }

    bool IsDigits(const std::string& text, size_t minsize, size_t maxsize)
    {
        if(text.size() < minsize || maxsize < text.size())
            return false;
        for(char c : text)
            if(c < '0' || '9' < c)
                return false;
        return true;
    }

    bool IsIdentifier(const std::string& text, size_t minsize, size_t maxsize)
    {
        if(text.size() < minsize || maxsize < text.size())
            return false;
        for(char c : text)
            if(!(('0' <= c && c <= '9') || ('A' <= c && c <= 'Z') || ('a' <= c && c <= 'z')))
                return false;
        return true;
    }

    uint64 Number(const std::string& digits)
    {
        uint64 Value = 0;
        for(char c : digits)
            Value = Value * 10 + (c - '0');
        return Value;
    }

    bool IsMoney(const std::string& text)
    {
        // 기존 ReqVan.Amount의 int 범위와 고정 필드 길이를 모두 지킨다.
        return IsDigits(text, 1, 12) && Number(text) <= 2147483647ULL;
    }

    bool IsDate(const std::string& text)
    {
        if(!IsDigits(text, 8, 8))
            return false;
        const uint64 Year = Number(text.substr(0, 4));
        const uint64 Month = Number(text.substr(4, 2));
        const uint64 Day = Number(text.substr(6, 2));
        if(Year < 1900 || Month < 1 || 12 < Month)
            return false;
        const sint32 Days[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
        const bool Leap = (Year % 4 == 0 && (Year % 100 != 0 || Year % 400 == 0));
        return 1 <= Day && Day <= (uint64) (Days[Month - 1] + (Month == 2 && Leap? 1 : 0));
    }

    void Pad(std::string& out, const std::string& text, size_t width)
    {
        out += text;
        out.append(width - text.size(), ' ');
    }

    struct PaymentInput
    {
        std::string operation;
        std::string terminal;
        std::string amount;
        std::string vat;
        std::string taxfree;
        std::string option;
        std::string original_date;
        std::string original_approval;
    };

    // 향후 VAN별 구현을 추가할 때 GLUE의 인자 규격은 바꾸지 않는다.
    class VanAdapter
    {
    public:
        virtual ~VanAdapter() = default;
        virtual bool Connect(id_socket socket) const = 0;
        virtual bool MakePacket(const PaymentInput& input, std::string& packet) const = 0;
        virtual size_t ResponseSize(const std::string& packet) const = 0;
        virtual size_t MinimumResponseSize(const std::string& packet) const {return ResponseSize(packet);}
        virtual bool IsShortError(const std::string& response) const {return false;}
        virtual PaymentResult ParsePacket(const std::string& packet, const std::string& response) const = 0;
    };

    class DaouAdapter : public VanAdapter
    {
    public:
        bool Connect(id_socket socket) const override
        {
            return Platform::Socket::Connect(socket, "127.0.0.1", 23738, 2000);
        }

        bool MakePacket(const PaymentInput& in, std::string& packet) const override
        {
            // VanDaouService.cs: GetCardReqTransactionCode / GetCashReqTransactionCode /
            // GetReqTransactionCode 및 PayCard / PayCash의 실제 송신 순서 기준.
            const bool Card = in.operation == "card_approve" || in.operation == "card_cancel";
            const bool Cash = in.operation == "cash_approve" || in.operation == "cash_cancel";
            const bool Cancel = in.operation == "card_cancel" || in.operation == "cash_cancel";
            if(!Card && !Cash)
                return false;
            if(!IsDigits(in.terminal, 8, 8) || !IsMoney(in.amount) || !IsMoney(in.vat) || !IsMoney(in.taxfree))
                return false;
            if(Number(in.amount) == 0 || Number(in.vat) + Number(in.taxfree) > Number(in.amount))
                return false;
            if(Card && !IsDigits(in.option, 2, 2))
                return false;
            if(Cash && in.option != "1" && in.option != "2")
                return false;
            if(Cancel)
            {
                if(!IsDate(in.original_date) || !IsIdentifier(in.original_approval, 1, 12))
                    return false;
            }
            else if(!in.original_date.empty() || !in.original_approval.empty())
                return false;

            packet.clear();
            packet += Card? (Cancel? "0400" : "0100") : (Cancel? "0420" : "0200");
            packet += Card? "10" : "40";
            Pad(packet, in.terminal, 8);
            packet += "0000";
            Pad(packet, "0", 14);
            Pad(packet, (Cash && Cancel)? (in.option == "1"? "A" : "B") : in.option, 2);
            Pad(packet, in.amount, 12);
            Pad(packet, "0", 12); // 봉사료
            Pad(packet, in.vat, 12);
            Pad(packet, in.taxfree, 12);
            Pad(packet, in.original_date, 8);
            Pad(packet, in.original_approval, 12);
            if(Cash)
            {
                Pad(packet, Cancel? "1" : "", 1); // 취소사유
                Pad(packet, "1", 1); // KeyIn: 에이전트에서 직접 입력
                Pad(packet, "", 30); // 카드번호/현금영수증 식별번호는 GLUE에서 받지 않는다.
            }
            Pad(packet, "", 42);
            return packet.size() == (Card? 144 : 176);
        }

        size_t ResponseSize(const std::string& packet) const override
        {
            // 원본의 출력메시지(1024바이트)까지 포함한 응답 필드 길이.
            return packet.substr(4, 2) == "10"? 1305 : 1310;
        }

        size_t MinimumResponseSize(const std::string& packet) const override
        {
            // 원본 C#은 넉넉한 버퍼에 읽는다. 출력메시지(최대 1024바이트)는
            // 승인번호/거래일시/승인금액 등의 검증에 필요한 고정 응답부가 아니다.
            return packet.substr(4, 2) == "10"? 281 : 286;
        }

        bool IsShortError(const std::string& response) const override
        {
            // 원본 C#은 짧은 응답의 첫 4자리 코드를 오류로 전달한다.
            // 0000/1000/2000만으로는 거래 완료를 판단하지 않는다.
            if(response.size() < 4 || 23 <= response.size())
                return false;
            const std::string Code = response.substr(0, 4);
            if(!IsIdentifier(Code, 4, 4) || Code == "0000" || Code == "1000" || Code == "2000")
                return false;
            for(size_t i = 4; i < response.size(); ++i)
                if(response[i] != ' ' && response[i] != '\0')
                    return false;
            return true;
        }

        PaymentResult ParsePacket(const std::string& packet, const std::string& response) const override
        {
            PaymentResult Result;
            Result.status = PS_Unknown;
            Result.error = "RESPONSE_INCOMPLETE";
            Result.received_bytes = (sint32) response.size();
            Result.agent_code = Field(response, 0, 4);
            Result.response_code = Field(response, 22, 4);
            // 전문의 전체 문자열을 UTF-8로 변환하기 전에 원본 바이트 위치로 읽는다.
            // CP949 메시지/카드번호/영수증 전문은 외부 DOM에 노출하지 않는다.
            if(!IsIdentifier(Result.agent_code, 4, 4))
                Result.agent_code.clear();
            if(!IsIdentifier(Result.response_code, 4, 4))
                Result.response_code.clear();
            if(IsShortError(response))
            {
                Result.status = PS_AgentError;
                Result.response_code = Result.agent_code;
                Result.error = (Result.agent_code == "0001")? "POS_REQUEST_PACKET_ERROR_RECONCILE" : "DAOU_SHORT_ERROR_RECONCILE";
                return Result;
            }
            // 오류 전문은 고정 응답부보다 짧을 수 있다. 응답코드까지 수신된 경우
            // CAT ID 및 업무코드를 먼저 확인한다. 성공은 기존 최소 길이를 유지한다.
            if(response.size() < 26 || ResponseSize(packet) < response.size())
            {
                BOSS_TRACE("[VAN] RESPONSE LENGTH: actual=%d fixed=%d max=%d",
                    (sint32) response.size(), (sint32) MinimumResponseSize(packet), (sint32) ResponseSize(packet));
                return Result;
            }

            Result.transaction_type = Field(response, 4, 4);
            Result.transaction_method = Field(response, 8, 2);
            Result.terminal_id = Field(response, 10, 8);
            if(!IsDigits(Result.transaction_type, 4, 4) ||
                Result.transaction_method != packet.substr(4, 2) ||
                Result.terminal_id != Field(packet, 6, 8) || Result.response_code.empty())
            {
                BOSS_TRACE("[VAN] HEADER CHECK: type=%d method=%d terminal=%d code=%d",
                    IsDigits(Result.transaction_type, 4, 4)? 1 : 0,
                    Result.transaction_method == packet.substr(4, 2)? 1 : 0,
                    Result.terminal_id == Field(packet, 6, 8)? 1 : 0,
                    !Result.response_code.empty()? 1 : 0);
                Result.transaction_type.clear();
                Result.transaction_method.clear();
                Result.terminal_id.clear();
                Result.error = "RESPONSE_MISMATCH";
                return Result;
            }
            if(Result.response_code != "0000")
            {
                Result.status = PS_AgentError;
                Result.error = "AGENT_ERROR_RECONCILE";
                return Result;
            }

            if(response.size() < MinimumResponseSize(packet))
            {
                BOSS_TRACE("[VAN] RESPONSE LENGTH: actual=%d fixed=%d max=%d",
                    (sint32) response.size(), (sint32) MinimumResponseSize(packet), (sint32) ResponseSize(packet));
                return Result;
            }
            Result.approval_date = Field(response, 42, 14);
            Result.unique_no = Field(response, 56, 12);
            Result.approval_number = Field(response, 68, 12);
            Result.amount = Field(response, (Result.transaction_method == "10")? 158 : 103, 12);
            Result.installment = Field(packet, 32, 2);
            const bool DateOK = IsDigits(Result.approval_date, 14, 14) && IsDate(Result.approval_date.substr(0, 8)) &&
                Number(Result.approval_date.substr(8, 2)) <= 23 && Number(Result.approval_date.substr(10, 2)) <= 59 &&
                Number(Result.approval_date.substr(12, 2)) <= 59;
            const bool ApprovalOK = IsIdentifier(Result.approval_number, 1, 12);
            const bool UniqueOK = IsIdentifier(Result.unique_no, 1, 12);
            const bool AmountOK = IsMoney(Result.amount) && Number(Result.amount) == Number(Field(packet, 34, 12));
            if(!DateOK || !ApprovalOK || !UniqueOK || !AmountOK)
            {
                // 실제 카드/승인 식별자나 원문을 로그로 출력하지 않는다.
                BOSS_TRACE("[VAN] APPROVAL CHECK: date=%d(%d) approval=%d(%d) unique=%d(%d) amount=%d(%d)",
                    DateOK? 1 : 0, (sint32) Result.approval_date.size(),
                    ApprovalOK? 1 : 0, (sint32) Result.approval_number.size(),
                    UniqueOK? 1 : 0, (sint32) Result.unique_no.size(),
                    AmountOK? 1 : 0, (sint32) Result.amount.size());
                Result.approval_date.clear();
                Result.unique_no.clear();
                Result.approval_number.clear();
                Result.amount.clear();
                Result.installment.clear();
                Result.error = "APPROVAL_FIELDS_MISMATCH";
                return Result;
            }
            Result.status = PS_Approved;
            Result.error.clear();
            return Result;
        }
    };

    const VanAdapter* FindVan(const String& name)
    {
        static const DaouAdapter Daou;
        // 다른 OS/단말용 VAN 코드는 실제 전문과 SDK 확인 후 등록한다.
        return name == "DAOWIN"? &Daou : nullptr;
    }

    bool IsSupportedPlatform()
    {
        // The registered DAOU adapter uses a loopback TCP agent, not Win32.
        // Native runtimes may attempt that connection; browser raw TCP still
        // requires a separate supported transport and must not be pretended.
        #if !BOSS_WASM
            return true;
        #else
            return false;
        #endif
    }

    struct SocketScope
    {
        id_socket socket = nullptr;
        ~SocketScope()
        {
            if(socket)
                Platform::Socket::Close(socket, 1000);
        }
    };

    String PackResult(const PaymentResult& result)
    {
        // 모든 문자열은 GLUE 내부의 상수 또는 검증된 ASCII 식별자다.
        // 원본 VAN 응답/카드정보는 Tasking 외부로 전달하지 않는다.
        return String::Format("%d|%d|%s|%s|%s|%s|%s|%s|%s|%s|%s|%s|%s|END",
            result.status, result.received_bytes, result.error.c_str(),
            result.response_code.c_str(), result.agent_code.c_str(),
            result.transaction_type.c_str(), result.transaction_method.c_str(),
            result.terminal_id.c_str(), result.approval_date.c_str(), result.approval_number.c_str(),
            result.unique_no.c_str(), result.amount.c_str(), result.installment.c_str());
    }

    PaymentResult ExecutePayment(const VanAdapter& adapter, const std::string& packet, id_common common)
    {
        PaymentResult Result;
        SocketScope Scope;
        BOSS_TRACE("[VAN] WORKER OPEN begin");
        Scope.socket = Platform::Socket::OpenForTCP();
        BOSS_TRACE("[VAN] WORKER OPEN end: %d", Scope.socket? 1 : 0);
        const auto ConnectBegin = std::chrono::steady_clock::now();
        BOSS_TRACE("[VAN] WORKER CONNECT begin");
        const bool Connected = Scope.socket && adapter.Connect(Scope.socket);
        BOSS_TRACE("[VAN] WORKER CONNECT end: %d (%d ms)", Connected? 1 : 0,
            (sint32) std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - ConnectBegin).count());
        if(!Connected)
        {
            Result.error = "CONNECT_FAILED";
            return Result;
        }
        if(Tasking::IsReleased(common))
        {
            Result.error = "RELEASED_BEFORE_SEND";
            return Result;
        }

        // Send 실패도 일부가 전달되었을 수 있으므로 결과 미확인으로 처리한다.
        Result.status = PS_Unknown;
        Result.error = "SEND_UNKNOWN";
        BOSS_TRACE("[VAN] WORKER SEND begin: %d bytes", (sint32) packet.size());
        const sint32 Sent = Platform::Socket::Send(Scope.socket, (bytes) packet.data(), (sint32) packet.size(), 3000);
        BOSS_TRACE("[VAN] WORKER SEND end: %d bytes", Sent);
        if(Sent != (sint32) packet.size())
            return Result;

        BOSS_TRACE("[VAN] SEND completed (%d bytes)", (sint32) packet.size());
        const size_t Expected = adapter.ResponseSize(packet);
        std::string Response;
        Response.reserve(Expected);
        const auto Deadline = std::chrono::steady_clock::now() + std::chrono::seconds(80);
        auto LastReceive = std::chrono::steady_clock::now();
        uint08 Block[512];
        while(Response.size() < Expected && std::chrono::steady_clock::now() < Deadline)
        {
            if(Tasking::IsReleased(common))
                break;
            const auto Remain = std::chrono::duration_cast<std::chrono::milliseconds>(Deadline - std::chrono::steady_clock::now()).count();
            if(Remain <= 0)
                break;
            const sint32 Want = (sint32) ((Expected - Response.size() < sizeof(Block))? Expected - Response.size() : sizeof(Block));
            const sint32 Read = Platform::Socket::Recv(Scope.socket, Block, Want, (Remain < 1000)? (sint32) Remain : 1000);
            if(0 < Read && Read <= Want)
            {
                Response.append((const char*) Block, Read);
                LastReceive = std::chrono::steady_clock::now();
            }
            else if(Read == -10035 && Platform::Socket::IsConnected(Scope.socket))
            {
                // TCP 분할 수신을 고려하여 4바이트 직후 바로 종료하지 않는다.
                if(std::chrono::steady_clock::now() - LastReceive >= std::chrono::seconds(2))
                {
                    if(adapter.IsShortError(Response))
                    {
                        BOSS_TRACE("[VAN] SHORT ERROR response (%d bytes)", (sint32) Response.size());
                        break;
                    }
                    // 응답코드까지 도착한 짧은 오류 전문도 80초까지 기다리지 않는다.
                    if(26 <= Response.size() && Response.size() < adapter.MinimumResponseSize(packet) &&
                        adapter.ParsePacket(packet, Response).status == PS_AgentError)
                    {
                        BOSS_TRACE("[VAN] ERROR HEADER received (%d bytes)", (sint32) Response.size());
                        break;
                    }
                    if(adapter.MinimumResponseSize(packet) <= Response.size())
                    {
                        BOSS_TRACE("[VAN] FIXED RESPONSE received: %d bytes (optional output tail incomplete)",
                            (sint32) Response.size());
                        break;
                    }
                }
                continue; // Boss2D Socket의 read timeout 반환값
            }
            else
                break;
        }
        Result = adapter.ParsePacket(packet, Response);
        if(Response.empty())
            Result.error = "NO_RESPONSE_RECONCILE";
        BOSS_TRACE("[VAN] RECEIVE status=%d bytes=%d agent=%s response=%s error=%s", Result.status, Result.received_bytes,
            Result.agent_code.c_str(), Result.response_code.c_str(), Result.error.c_str());
        if(adapter.IsShortError(Response))
            BOSS_TRACE("[VAN] DAOU SHORT ERROR code=%s", Result.agent_code.c_str());
        return Result;
    }

    sint32 RunPayment(buffer& self, Queue<buffer>& query, Queue<buffer>& answer, id_common common)
    {
        const String Input = String::FromBuffer(self);
        self = nullptr;
        PaymentResult Result;
        // 현재 등록된 어댑터만 호출한다. 임의 host/port 또는 임의 프로토콜 송신 불가.
        const sint32 Separator = Input.Find(0, "|");
        const auto* Adapter = (0 < Separator)? FindVan(Input.Left(Separator)) : nullptr;
        if(Adapter)
            Result = ExecutePayment(*Adapter, Text(Input.Offset(Separator + 1)), common);
        else
            Result.error = "UNSUPPORTED_VAN";
        answer.Enqueue(PackResult(Result).ToBuffer());
        return -1;
    }

    struct PaymentState
    {
        // 한 프로세스에서 동시에 하나만 진행. 위젯 이동으로 결제 중복 요청하지 않는다.
        id_tasking task = nullptr;
        bool confirming = false;
        sint32 confirm_procedure = -1;
        ZayGlue::Host confirm_host;
        String confirm_view;
        String confirm_message;
        String confirm_packet;
        bool reconcile_required = false;
        bool result_pending = false;
        bool prepared_retry = false;
        String last_request_packet;
        sint32 ticket = 0;
        String owner;
        String dom;
        String van;
        String result;
        sint32 status = PS_NotSent;
        String prepared_owner;
        String prepared_packet;
        String prepared_van;
        String prepared_operation;
        String prepared_amount;
        String prepared_terminal;
        String prepared_original_date;
        String prepared_original_approval;
        std::chrono::steady_clock::time_point prepared_at;
    };

    PaymentState& State()
    {
        static PaymentState Instance;
        return Instance;
    }

    String Owner(const String& viewname)
    {
        const chars Url = Asset::GetWebFilesUrl();
        return viewname + '|' + String(Url? Url : "");
    }

    bool IsLocalAppSite(const std::string& url)
    {
        size_t Begin = 0;
        if(url.compare(0, 7, "http://") == 0) Begin = 7;
        else if(url.compare(0, 8, "https://") == 0) Begin = 8;
        else return false;
        if(url.find_first_of("\\\r\n\t ") != std::string::npos)
            return false;
        const size_t End = url.find_first_of("/?#", Begin);
        const std::string Authority = url.substr(Begin, End == std::string::npos? End : End - Begin);
        const size_t Colon = Authority.find(':');
        const std::string Host = Authority.substr(0, Colon);
        if(Host != "localhost" && Host != "127.0.0.1")
            return false;
        if(Colon != std::string::npos)
        {
            const std::string Port = Authority.substr(Colon + 1);
            if(!IsDigits(Port, 1, 5) || Number(Port) == 0 || 65535 < Number(Port))
                return false;
        }
        return true;
    }

    String DisplayOwner(const String& owner)
    {
        String Result;
        for(sint32 i = 0, iend = (owner.Length() < 180)? owner.Length() : 180; i < iend; ++i)
        {
            const uint08 C = (uint08) owner[i];
            Result += (0x20 <= C && C <= 0x7E)? (char) C : '?';
        }
        return Result;
    }

    bool IsDom(const String& dom)
    {
        if(dom.Left(2) != "d." || dom.Length() < 3 || 200 < dom.Length())
            return false;
        const std::string Name = Text(dom.Offset(2));
        if(Name.front() == '.' || Name.back() == '.' || Name.find("..") != std::string::npos)
            return false;
        for(char c : Name)
            if(!(('a' <= c && c <= 'z') || ('A' <= c && c <= 'Z') || ('0' <= c && c <= '9') || c == '_' || c == '.'))
                return false;
        return true;
    }

    void Store(const String& dom, sint32 ticket, const String& packed)
    {
        const Strings Values = String::Split(packed, '|');
        if(Values.Count() != 14 || Values[13] != "END")
            return;
        const String Prefix = dom.Offset(2) + '.';
        ZayWidgetDOM::SetValue(Prefix + "ticket", String::FromInteger(ticket));
        ZayWidgetDOM::SetValue(Prefix + "status", Values[0]);
        ZayWidgetDOM::SetValue(Prefix + "received_bytes", Values[1]);
        static const chars Keys[] = {"error", "response_code", "agent_code", "transaction_type",
            "transaction_method", "terminal_id", "approval_date", "approval_number", "unique_no", "amount", "installment"};
        for(sint32 i = 0; i < 11; ++i)
            ZayWidgetDOM::SetValue(Prefix + Keys[i], '\'' + Values[i + 2] + '\'');
    }

    void Collect()
    {
        auto& S = State();
        if(!S.task)
            return;
        if(auto Answer = Tasking::GetAnswer(S.task))
        {
            S.result = String::FromBuffer(Answer);
            Tasking::Release(S.task, true);
            S.task = nullptr;
        }
        else if(!Tasking::IsAlive(S.task))
        {
            // 종료 직전에 enqueue된 결과까지 확인한다.
            if(auto LastAnswer = Tasking::GetAnswer(S.task))
                S.result = String::FromBuffer(LastAnswer);
            else
            {
                PaymentResult Missing;
                Missing.status = PS_Unknown;
                Missing.error = "TASK_ENDED_RECONCILE";
                S.result = PackResult(Missing);
            }
            Tasking::Release(S.task, true);
            S.task = nullptr;
        }
        else
            return;

        const Strings Values = String::Split(S.result, '|');
        if(Values.Count() == 14 && Values[13] == "END")
            S.status = Parser::GetInt(Values[0]);
        else
        {
            PaymentResult Missing;
            Missing.status = PS_Unknown;
            Missing.error = "RESULT_INVALID_RECONCILE";
            S.status = PS_Unknown;
            S.result = PackResult(Missing);
        }
        S.reconcile_required = (S.status == PS_Unknown || S.status == PS_AgentError);
        BOSS_TRACE("[VAN] COLLECT ticket=%d status=%d reconcile=%d", S.ticket, S.status, S.reconcile_required? 1 : 0);
    }

    void ConfirmPayment(payload data)
    {
        (void) data;
        auto& S = State();
        if(!S.confirming || S.confirm_procedure == -1)
            return;
        // One-shot. A nested native message loop must never reopen the dialog.
        const sint32 Procedure = S.confirm_procedure;
        S.confirm_procedure = -1;
        Platform::SubProcedure(Procedure);

        const auto Host = S.confirm_host;
        const String ViewName = S.confirm_view;
        const String Packet = S.confirm_packet;
        const String Message = S.confirm_message;
        S.confirm_packet.Empty();
        S.confirm_message.Empty();

        PaymentResult Failed;
        if(!Host.IsAlive() || S.owner != Owner(ViewName))
            Failed.error = "OWNER_CHANGED_BEFORE_CONFIRM";
        else
        {
            BOSS_TRACE("[VAN] CONFIRM begin (deferred UI procedure)");
            const sint32 Confirmed = Platform::Popup::MessageDialog("VAN Payment", Message, DBT_YesNo);
            BOSS_TRACE("[VAN] CONFIRM end: %d", Confirmed);
            if(Confirmed != 0)
                Failed.error = "USER_CANCELLED";
            else if(!Host.IsAlive() || S.owner != Owner(ViewName))
                Failed.error = "OWNER_CHANGED_BEFORE_SEND";
            else
            {
                S.task = Tasking::Create(RunPayment, (S.van + '|' + Packet).ToBuffer());
                if(!S.task)
                    Failed.error = "TASK_CREATE_FAILED";
            }
        }
        if(!S.task)
        {
            S.status = PS_NotSent;
            S.result = PackResult(Failed);
        }
        S.confirming = false;
    }
}

bool GluePayment::Register(ZaySon& NewZayson, const ZayGlue::Bindings& bindings)
{
    const auto Host = bindings.host;
    const String ViewName = bindings.viewname;

    ////////////////////////////////////////////////////////////////////////////////
    // vanconnect: 연결 가능 여부만 확인하며 결제 전문은 보내지 않는다.
    NewZayson.AddGlue("vanconnect", ZAY_DECLARE_GLUE(params, Host)
    {
        if(!params.CanReturn())
            return;
        sint32 Result = -1;
        Collect();
        if(Host.IsAlive() && params.ParamCount() == 1 && IsSupportedPlatform())
        if(auto Adapter = FindVan(params.Param(0).ToText()))
        {
            if(State().task || State().confirming)
                Result = -2;
            else
            {
                SocketScope Scope;
                Scope.socket = Platform::Socket::OpenForTCP();
                BOSS_TRACE("[VAN] UI CONNECT begin");
                Result = (Scope.socket && Adapter->Connect(Scope.socket))? 1 : 0;
                BOSS_TRACE("[VAN] UI CONNECT end: %d", Result);
            }
        }
        params.Return(String::FromInteger(Result));
    }, "[Van:'DAOWIN']", "VAN 에이전트 연결 확인(1:정상,0:실패,-1:미지원,-2:거래중)");

    ////////////////////////////////////////////////////////////////////////////////
    // vanmakepacket: 원본 전문 생성. 이 함수만으로는 결제하지 않는다.
    NewZayson.AddGlue("vanmakepacket", ZAY_DECLARE_GLUE(params, Host, ViewName)
    {
        if(!params.CanReturn())
            return;
        String Packet;
        Collect();
        auto& S = State();
        if(Host.IsAlive() && IsSupportedPlatform() && !S.task && !S.confirming && !S.result_pending)
        {
            S.prepared_packet.Empty();
            S.prepared_retry = false;
            const bool Retry = (params.ParamCount() == 10 && params.Param(9).ToText() == "retry_verified");
            if(params.ParamCount() == 7 || params.ParamCount() == 9 || Retry)
            {
                const String VanName = params.Param(0).ToText();
                if(auto Adapter = FindVan(VanName))
                {
                    PaymentInput In;
                    In.operation = Text(params.Param(1).ToText());
                    In.terminal = Text(params.Param(2).ToText());
                    In.amount = Text(params.Param(3).ToText());
                    In.vat = Text(params.Param(4).ToText());
                    In.taxfree = Text(params.Param(5).ToText());
                    In.option = Text(params.Param(6).ToText());
                    if(9 <= params.ParamCount())
                    {
                        In.original_date = Text(params.Param(7).ToText());
                        In.original_approval = Text(params.Param(8).ToText());
                    }
                    std::string Wire;
                    const chars SiteUrl = Asset::GetWebFilesUrl();
                    const bool LocalRetry = (Retry && In.operation == "card_cancel" && SiteUrl && IsLocalAppSite(SiteUrl));
                    if((!Retry || LocalRetry) && Adapter->MakePacket(In, Wire))
                    {
                        const String Candidate(Wire.c_str(), (sint32) Wire.size());
                        // 미확인 거래 잠금은 같은 로컬 앱의 동일 취소 전문에만 예외를 허용한다.
                        if(!S.reconcile_required || (LocalRetry && S.owner == Owner(ViewName) && S.van == VanName &&
                            (S.status == PS_AgentError || S.status == PS_Unknown) && S.last_request_packet == Candidate))
                        {
                            Packet = Candidate;
                            S.prepared_retry = LocalRetry;
                            S.prepared_packet = Packet;
                            S.prepared_owner = Owner(ViewName);
                            S.prepared_van = VanName;
                            S.prepared_operation = String(In.operation.c_str());
                            S.prepared_amount = String(In.amount.c_str());
                            S.prepared_terminal = String(In.terminal.c_str());
                            S.prepared_original_date = String(In.original_date.c_str());
                            S.prepared_original_approval = String(In.original_approval.c_str());
                            S.prepared_at = std::chrono::steady_clock::now();
                        }
                    }
                }
            }
        }
        params.Return('\'' + Packet + '\'');
    }, "[Van:'DAOWIN'][Operation:'card_approve'][Terminal:'12345678'][Amount:1000][Vat:91][TaxFree:0][Option:'00']#[OriginalDate:'20261202'][OriginalApproval:'12345678']#[Retry:'retry_verified']",
        "VAN 전문 생성(card_approve/card_cancel/cash_approve/cash_cancel, 실패시 빈 문자열, retry_verified는 로컬에서 미취소 확인 후 동일 카드취소 재시도 전용)");

    ////////////////////////////////////////////////////////////////////////////////
    // vanrequest: 1회성 전문 송신. 로컬 앱은 직접 진행, 원격 앱은 지연 확인창.
    NewZayson.AddGlue("vanrequest", ZAY_DECLARE_GLUE(params, Host, ViewName)
    {
        if(!params.CanReturn())
            return;
        Collect();
        auto& S = State();
        if(!Host.IsAlive() || !IsSupportedPlatform() || params.ParamCount() != 3 || S.task || S.confirming || S.result_pending)
        {
            params.Return("0");
            return;
        }
        const String VanName = params.Param(0).ToText();
        const String Dom = params.Param(1).ToText();
        const String Packet = params.Param(2).ToText();
        const String CurOwner = Owner(ViewName);
        if(!FindVan(VanName) || !IsDom(Dom) || Packet.Length() == 0 || Packet != S.prepared_packet ||
            CurOwner != S.prepared_owner || VanName != S.prepared_van ||
            std::chrono::steady_clock::now() - S.prepared_at > std::chrono::minutes(5))
        {
            params.Return("0");
            return;
        }
        const String Operation = S.prepared_operation;
        const chars RequestSite = Asset::GetWebFilesUrl();
        if((S.prepared_retry && (!RequestSite || !IsLocalAppSite(RequestSite) || Operation != "card_cancel")) ||
            (S.reconcile_required && (!S.prepared_retry || S.owner != CurOwner || S.van != VanName ||
                (S.status != PS_AgentError && S.status != PS_Unknown) || S.last_request_packet != Packet)))
        {
            params.Return("0");
            return;
        }
        if(S.prepared_retry)
            BOSS_TRACE("[VAN] OPERATOR VERIFIED cancellation retry");
        S.prepared_retry = false;
        S.prepared_packet.Empty(); // 취소하더라도 이 전문은 재사용하지 않는다.
        // 잠금은 검증된 동일 요청의 실제 접수 시에만 해제한다.
        S.reconcile_required = false;
        S.last_request_packet = Packet;
        String Message = String::Format("App: %s\nVAN: %s\nOperation: %s\nAmount: %s KRW\nTerminal: %s",
            (chars) DisplayOwner(CurOwner), (chars) VanName, (chars) Operation, (chars) S.prepared_amount, (chars) S.prepared_terminal);
        if(0 < S.prepared_original_date.Length())
            Message += String::Format("\nOriginal: %s / %s", (chars) S.prepared_original_date, (chars) S.prepared_original_approval);
        Message += "\n\n실제 결제 또는 취소 요청을 전송하시겠습니까?";
        if(S.ticket == 2147483647)
            S.ticket = 0;
        ++S.ticket;
        S.owner = CurOwner;
        S.dom = Dom;
        S.van = VanName;
        S.status = PS_Pending;
        PaymentResult Pending;
        Pending.status = PS_Pending;
        S.result = PackResult(Pending);
        Store(Dom, S.ticket, S.result);
        // 로컬 POS에서 이미 결제/취소 버튼을 눌렀으므로 별도 네이티브 확인창은 생략한다.
        // 원격 앱에는 기존 확인을 유지한다. 중복 요청/미확인 거래 차단은 공통이다.
        const chars SiteUrl = Asset::GetWebFilesUrl();
        if(SiteUrl && IsLocalAppSite(SiteUrl))
        {
            S.result_pending = true;
            BOSS_TRACE("[VAN] LOCAL APP request (no additional confirmation)");
            S.task = Tasking::Create(RunPayment, (S.van + '|' + Packet).ToBuffer());
            if(!S.task)
            {
                PaymentResult Failed;
                Failed.error = "TASK_CREATE_FAILED";
                S.status = PS_NotSent;
                S.result = PackResult(Failed);
                Store(Dom, S.ticket, S.result);
            }
            params.Return(String::FromInteger(S.ticket));
            return;
        }
        // 원격 앱에서는 현재 위젯 실행을 종료한 뒤 확인창을 연다.
        S.confirm_host = Host;
        S.confirm_view = ViewName;
        S.confirm_message = Message;
        S.confirm_packet = Packet;
        S.confirming = true;
        S.result_pending = true;
        S.confirm_procedure = Platform::AddProcedure(PE_100MSEC, ConfirmPayment);
        if(S.confirm_procedure == -1)
        {
            PaymentResult Failed;
            Failed.error = "CONFIRM_SCHEDULE_FAILED";
            S.status = PS_NotSent;
            S.result = PackResult(Failed);
            S.confirm_packet.Empty();
            S.confirm_message.Empty();
            S.confirming = false;
            S.result_pending = false;
            Store(Dom, S.ticket, S.result);
            params.Return("0");
            return;
        }
        params.Return(String::FromInteger(S.ticket));
    }, "[Van:'DAOWIN'][Dom:'d.payment'][Packet:packet]", "VAN 비동기 거래 요청(반환값: ticket, 0은 미요청)");

    ////////////////////////////////////////////////////////////////////////////////
    // vanparsepacket: Tasking 결과를 UI 스레드에서 수집하여 DOM으로 전개한다.
    // jumpcall Gate 등에서 100~250ms 간격으로 호출한다(상태 0이면 대기).
    NewZayson.AddGlue("vanparsepacket", ZAY_DECLARE_GLUE(params, Host, ViewName)
    {
        if(!params.CanReturn())
            return;
        Collect();
        auto& S = State();
        if(!Host.IsAlive() || params.ParamCount() != 3 || S.ticket == 0 ||
            S.van != params.Param(0).ToText() || S.ticket != params.Param(1).ToInteger() ||
            S.dom != params.Param(2).ToText() || S.owner != Owner(ViewName))
        {
            params.Return("-4");
            return;
        }
        if(S.status != PS_Pending)
        {
            Store(S.dom, S.ticket, S.result);
            if(S.result_pending)
                BOSS_TRACE("[VAN] DOM PUBLISHED ticket=%d status=%d", S.ticket, S.status);
            S.result_pending = false;
        }
        params.Return(String::FromInteger(S.status));
    }, "[Van:'DAOWIN'][Ticket:ticket][Dom:'d.payment']", "VAN 응답 수집(0:대기,1:승인,-1:미송신,-2:결과미확인,-3:VAN오류,-4:잘못된 ticket)");
    return true;
}

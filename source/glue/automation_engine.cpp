// C++17. All target interaction is supplied through session callbacks.
#include "automation_engine.hpp"
#include "automation_json.hpp"



#include <algorithm>
#include <cmath>
#include <iomanip>
#include <locale>
#include <map>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace BOSS::Automation {
namespace report_detail {
using Json = nlohmann::json;
using std::string;

inline constexpr char style[] = R"CSS(
*{box-sizing:border-box}
:root{--ink:#161f2c;--dull:#576779;--line:#dbe3e7;--mint:#58e2c5;--teal:#096853;--red:#a63042}
body{margin:0;font:14px/1.55 'Segoe UI','Malgun Gothic','Noto Sans CJK KR',sans-serif;background:#f3f6f8;color:var(--ink);font-variant-numeric:tabular-nums;overflow-wrap:anywhere;word-break:keep-all}
.wrap{width:min(1170px,94%);margin:auto}
header{background:#181d25;color:white;padding:25px 0 33px}
.flex,nav,.spread,.brand{display:flex;gap:12px;align-items:center;flex-wrap:wrap}
.spread{justify-content:space-between}
.brand{font-size:20px;font-weight:700;letter-spacing:.3px}
.brand span{font-size:14px;color:#bfccd9;font-weight:500;padding-left:15px;border-left:1px solid #465360}
.mark{border:2px solid var(--mint);border-radius:6px;width:20px;height:20px;display:grid;place-content:center}
.mark:before{content:'';background:var(--mint);width:6px;height:6px;border-radius:50%}
nav{gap:22px;font-size:13px}nav a{color:#c9d3df;text-decoration:none}a:hover,a:focus-visible{text-decoration:underline}
header h1{font-size:clamp(25px,4vw,35px);margin:26px 0 10px;line-height:1.3;letter-spacing:-.5px}
header .meta{color:#b9c6d1;gap:18px;font-size:13px}
header .chip{color:#8bf1da;background:#203e3e}header .chip.bad{color:#ffb6b6;background:#452b35}
header .why{margin:12px 0 0;color:#e4e9ec}
h2{font-size:21px;letter-spacing:-.4px;margin:0}
h3{font-size:16px;margin:0}
section{margin:26px 0 0;scroll-margin-top:12px}
.count{color:var(--teal);font-size:.85em;margin-left:5px}
.dim,small{color:var(--dull);font-size:13px}
.dim{margin:5px 0 12px}
.panel,.metrics{border:1px solid var(--line);border-radius:14px;background:white;overflow:hidden}
.metrics{display:grid;grid-template-columns:repeat(6,1fr);gap:1px;background:var(--line);margin-top:18px}
.metric{padding:17px 20px;background:white;font-size:13px;color:var(--dull)}
.metric strong{font-size:26px;color:var(--ink);display:block;margin-top:3px;font-weight:650}
.bad,.metric strong.bad{color:var(--red)}
.chip{display:inline-flex;background:#e1f6ed;color:var(--teal);padding:3px 10px;font-size:12px;font-weight:650;border-radius:8px;align-items:center;gap:5px}
.chip.bad{background:#fbe9eb;color:var(--red)}.chip.idle{background:#eef1f5;color:#485a70}
.empty{padding:16px;color:var(--dull);margin:0}
table{width:100%;border-collapse:collapse;text-align:left;font-size:13px}
th,td{padding:12px 16px;vertical-align:middle}
th{background:#eaf0f3;color:#4a5c71;white-space:nowrap;font-weight:600}
td{border-top:1px solid #e5ebef}
.end{text-align:right;white-space:nowrap}
.flow th:last-child{width:13%}
.flow td:first-child,.flow td:nth-child(2){width:31%}
.arrow{color:var(--teal);padding-right:7px}
.index{font-size:12px;font-weight:bold;color:#547284;margin-right:6px}
.screens{display:grid;grid-template-columns:repeat(2,minmax(0,1fr));gap:16px}
article{align-self:start}
article>.spread{padding:17px 18px 12px}
article .diagram{background:#f6f9fa;border-block:1px solid var(--line);text-align:center}
.canvas{overflow:auto;padding:20px}
.stage{position:relative;margin:auto;background:white;box-shadow:0 0 0 1px #bac8d2,0 3px 10px #162b4214}
.stage img{position:absolute;inset:0;width:100%;height:100%}
.stage svg{position:relative;display:block;overflow:visible;width:100%;height:auto}
.shot-name{display:inline-block;margin:10px 0 0;font-size:12px}
.shot-name:only-child{margin-bottom:10px}
.original{accent-color:var(--teal);margin:0 5px 1px 16px;vertical-align:middle}
.original+label{font-size:12px;color:var(--teal);cursor:pointer;font-weight:bold}
@media screen{
.original:checked~.canvas{max-height:75vh}
.original:checked~.canvas .stage{width:max-content;max-width:none!important}
.original:checked~.canvas img{position:static;display:block;width:auto;height:auto}
.original:checked~.canvas svg{display:none}
}
ul{list-style:none;margin:0;padding:0}
li{display:flex;gap:11px;align-items:flex-start;padding:12px 18px;font-size:13px}
li+li{border-top:1px solid var(--line)}
.pin{border-radius:50%;font-size:12px;flex:0 0 23px;line-height:23px;text-align:center;background:#107860;color:white;font-weight:bold}
.pin.block{background:#ae384a}
.pin.confirm{background:#965900}
li div{flex:1;min-width:0}li small{display:block;font-size:12px;margin-top:3px}
li .chip{align-self:flex-start}
.log td:first-child,.log td:nth-child(4),.log td:nth-child(5){white-space:nowrap}
.log td:nth-child(2){width:22%}
.log td:nth-child(3){width:25%}
.log td small{display:block;margin-top:4px}
.summary{padding:13px 16px;border-bottom:1px solid var(--line);color:var(--dull);gap:24px;font-size:13px}
.summary b{color:var(--ink);margin-left:6px}
footer{padding:23px 0 34px;color:var(--dull);font-size:12px}
@media(max-width:930px){.metrics{grid-template-columns:repeat(3,1fr)}.screens{grid-template-columns:minmax(0,1fr)}th,td{padding:10px}}
@media(max-width:750px){.log thead{display:none}.log tr{display:flex;flex-wrap:wrap;align-items:center;gap:6px 14px;padding:12px 14px}.log tr+tr{border-top:1px solid var(--line)}.log tr td,.log tr td:nth-child(n){border:0;padding:0;width:auto}.log tr td:nth-child(3){flex:1 1 100%;order:4;font-weight:600}.log tr td:last-child{flex:1 1 100%;order:5}.log td:first-child{color:var(--dull)}.log td small{display:inline;margin-left:5px}.summary{gap:5px 12px}}
@media(max-width:520px){.metric{padding:11px}.metric strong{font-size:21px}header{padding:20px 0}header h1{margin-top:19px}header .meta{gap:6px 14px}nav{gap:16px}article>.spread,li{padding:12px}.flow th,.flow td{font-size:12px;padding:8px 6px}.flow .index{display:block}.flow .arrow{display:none}.summary span{flex:1 1 45%}}
@page{margin:13mm}
@media print{body{background:white;color:black;font-size:10pt}.wrap{width:100%}nav{display:none}header{background:white;color:#182636;border-bottom:2px solid #263d48;padding:0 0 10pt}header .meta,header .why,.brand span,header .chip,header .chip.bad{color:#344454}.metrics{grid-template-columns:repeat(6,1fr)}.metric{padding:7px}.metric strong{font-size:17px}h2,h3,.dim,article>.spread{break-after:avoid}li,tr,.metrics,.diagram{break-inside:avoid}.screens{display:block}.panel{overflow:visible}article{margin-bottom:10pt}svg{max-height:50mm}th,td{padding:5px}.pin,.chip{print-color-adjust:exact;-webkit-print-color-adjust:exact}li{padding:6px}}
.flow small{display:block;font-size:11px}
.table-wrap{overflow:auto}
.bad-text{color:var(--red)}
@media print{.table-wrap,.canvas{overflow:visible}.original,.original+label{display:none}.stage svg{max-height:none}}
)CSS";

// All app, model and event strings are untrusted, including identifiers.
inline string escape(const string& s) {
    string out;
    for (size_t i = 0; i < s.size(); ++i) {
        const auto c = static_cast<unsigned char>(s[i]);
        if (c < 32 || c == 127) continue;
        if (c == 0xe2 && i + 2 < s.size()) {
            const auto b = static_cast<unsigned char>(s[i + 1]);
            const auto d = static_cast<unsigned char>(s[i + 2]);
            if ((b == 0x80 && d >= 0xaa && d <= 0xae) ||
                (b == 0x81 && d >= 0xa6 && d <= 0xa9)) {
                i += 2;
                continue;
            }
        }
        switch (c) {
        case '&': out += "&amp;"; break;
        case '<': out += "&lt;"; break;
        case '>': out += "&gt;"; break;
        case '"': out += "&quot;"; break;
        case '\'': out += "&#39;"; break;
        default: out += s[i];
        }
    }
    return out;
}

inline const Json& field(const Json& obj, const char* key) {
    static const Json missing;
    const auto it = obj.find(key);
    return it == obj.end() ? missing : *it;
}

inline const Json& rows(const Json& obj, const char* key) {
    static const Json empty = Json::array();
    const auto& a = field(obj, key);
    return a.is_array() ? a : empty;
}

inline string text(const Json& obj, const char* key, const char* fallback = "") {
    const auto& v = field(obj, key);
    if (v.is_string()) {
        auto s = escape(v.get_ref<const string&>());
        if (!s.empty()) return s;
    }
    return fallback;
}

inline double number(const Json& obj, const char* key, double fallback = 0) {
    const auto& v = field(obj, key);
    if (!v.is_number()) return fallback;
    const double value = v.get<double>();
    return value >= 0 && value < 1e14 ? value : fallback;
}

inline string count(double value) {
    auto s = std::to_string(static_cast<long long>(value));
    for (size_t i = s.size(); i > 3; i -= 3) s.insert(i - 3, ",");
    return s;
}

inline string clock(double seconds, bool precise = false) {
    const long long ms = std::llround(seconds * 1000);
    std::ostringstream out;
    out.imbue(std::locale::classic());
    out << std::setfill('0');
    if (ms >= 3600000) out << std::setw(2) << ms / 3600000 << ':';
    out << std::setw(2) << ms / 60000 % 60 << ':' << std::setw(2) << ms / 1000 % 60;
    if (precise) out << '.' << std::setw(3) << ms % 1000;
    return out.str();
}

// bx261224 Keep three-digit IDs for older runs. Larger IDs never wrap to S000.
inline bool validScreenId(const string& id) {
    return id.size() >= 4 && id.size() <= 11 && id[0] == 'S' &&
        (id.size() == 4 || id[1] != '0') && id.find_first_not_of("0123456789",1) == string::npos;
}

// Only a sibling PNG named after this screen is a valid report resource.
inline string captureName(const Json& node) {
    const auto& key = field(node, "id");
    if (!key.is_string()) return {};
    const auto& id = key.get_ref<const string&>();
    if (!validScreenId(id)) return {};
    const auto file = id + ".png";
    return field(node, "capture") == file ? file : string{};
}

inline void diagram(std::ostream& out, const Json& node) {
    const double w = number(node, "width"), h = number(node, "height");
    if (!w || !h) return;
    const auto file = captureName(node);
    const double scale = (std::min)(536 / w, 350 / h);
    const double sw = scale * w, sh = scale * h;
    std::ostringstream paths, pins;
    for (auto* stream : {&paths, &pins}) {
        stream->imbue(std::locale::classic());
        *stream << std::fixed << std::setprecision(2);
    }
    std::vector<std::pair<double,double>> used;
    size_t i = 0;
    for (const auto& a : rows(node, "actions")) {
        ++i;
        const auto kind = text(a, "kind");
        if (kind != "tap" && kind != "swipe") continue;
        const auto risk = text(a, "risk");
        const char* color = risk == "safe" ? "#107860" : (risk == "dismiss" || risk == "confirm") ? "#965900" : "#ae384a";
        double x = number(a, "x", -1), y = number(a, "y", -1);
        if (x < 0 || y < 0 || x >= w || y >= h) continue;
        x *= scale;
        y *= scale;
        const auto line = [&](double u, double v, bool swipe) {
            paths << "<path d='M" << x << ' ' << y << " L" << u << ' ' << v << "' stroke='white' stroke-width='3'/>"
                  << "<path d='M" << x << ' ' << y << " L" << u << ' ' << v << "' stroke='" << color
                  << (swipe ? "' stroke-width='2' stroke-dasharray='4 3'/>" : "' stroke-width='1.5'/>")
                  << "<circle cx='" << (swipe ? u : x) << "' cy='" << (swipe ? v : y)
                  << "' r='3.5' stroke='white' fill='" << color << "'/>";
        };
        if (kind == "swipe") {
            const double x2 = number(a, "x2", -1), y2 = number(a, "y2", -1);
            if (x2 >= 0 && y2 >= 0 && x2 < w && y2 < h)
                line(x2 * scale, y2 * scale, true);
        }

        // Displace number labels only. The leader still ends at the precise tap point.
        double u = x, v = y, distance = 1e9;
        for (int dx = -16; dx <= 16; ++dx) {
            for (int dy = -10; dy <= 10; ++dy) {
                const double px = x + dx * 25, py = y + dy * 25;
                const double d = dx * dx + dy * dy;
                if (d >= distance || px < -5 || px > sw + 5 || py < -5 || py > sh + 5) continue;
                if (std::any_of(used.begin(), used.end(), [&](const auto& pos) {
                    return std::hypot(pos.first - px, pos.second - py) < 24;
                })) continue;
                u = px;
                v = py;
                distance = d;
            }
        }
        if (u != x || v != y) line(u, v, false);
        used.emplace_back(u, v);
        pins << "<g transform='translate(" << u << ',' << v << ")'><title>" << i << " · "
             << text(a, "label") << "</title><circle r='11' fill='" << color
             << "' stroke='white' stroke-width='1.5'/><text y='4' text-anchor='middle' "
                "font-size='11' font-weight='bold' fill='white'>" << i << "</text></g>";
    }
    out << "<div class='diagram'>";
    if (file.empty()) out << "<small class='shot-name'>"
        << (field(node,"captureFailed") == true ? "캡처 저장 실패" : "이번 실행 캡처 없음") << "</small>";
    else {
        const bool map = field(node,"controlMap") == true;
        out << "<small class='shot-name'>" << file << (map ? " · 컨트롤 배치도" : "") << "</small>"
            << "<input class='original' type='checkbox' id='raw-" << file << "'>"
            << "<label for='raw-" << file << "'>원본 보기</label>";
    }
    if (!file.empty() || !used.empty()) {
        // The SVG reserves the original aspect ratio even while the lazy PNG is loading.
        out << "<div class='canvas'><div class='stage' style='max-width:" << sw << "px'>";
        if (!file.empty())
            out << "<img loading='lazy' decoding='async' src='" << file << "' alt='"
                << text(node, "id") << " " << text(node, "label")
                << (field(node,"controlMap") == true ? " 컨트롤 배치도'>" : " 캡처'>");
        out << "<svg role='img' aria-label='화면 내 후보 위치' viewBox='0 0 " << sw << ' ' << sh << "'>"
            << paths.str() << pins.str() << "</svg></div></div>";
    }
    out << "</div>";
}

inline void candidate(std::ostream& out, size_t index, const Json& a, bool desktop) {
    const auto risk = text(a, "risk"), kind = text(a, "kind");
    const auto amount = number(a, "count"), total = number(a, "total", amount);
    out << "<li><span class='pin " << (risk == "safe" ? "" : (risk == "dismiss" || risk == "confirm") ? "confirm" : "block")
        << "'>" << index << "</span><div><b>" << text(a, "label", "이름 없음") << "</b><small>";
    if (kind == "tap" || kind == "swipe") {
        out << (kind == "tap" ? "터치" : "스와이프") << " (" << number(a, "x") << ", " << number(a, "y") << ')';
        if (kind == "swipe") out << " → (" << number(a, "x2") << ", " << number(a, "y2") << ')';
    } else out << (kind == "back" ? "뒤로" : kind);
    const auto outcome = text(a, "outcome");
    if (outcome == "app_closed") out << " · <b class='bad-text'>앱 종료 확인 · 이 화면에서 제외</b>";
    else if (outcome == "app_minimized") out << " · <b class='bad-text'>본창 최소화 확인 · 이 화면에서 제외</b>";
    else if (outcome == "app_maximized") out << " · <b class='bad-text'>본창 최대화 확인 · 이 화면에서 제외</b>";
    else if (outcome == "program_blocked") out << " · <b class='bad-text'>사용자 지정 · 이 앱의 모든 화면에서 누름 금지</b>";
    else if (outcome == "user_blocked") out << " · <b class='bad-text'>사용자 지정 · 이 화면에서 누름 금지</b>";
    else if (field(a, "minimize") == true) out << " · <b class='bad-text'>본창 최소화 버튼 · 입력 제외</b>";
    else if (field(a, "maximize") == true) out << " · <b class='bad-text'>본창 최대화 버튼 · 입력 제외</b>";
    else if (outcome == "popup_closed") out << " · <b class='arrow'>팝업 닫힘 확인</b>";
    else if (desktop) out << " · " << (risk == "dismiss" ? "내부 닫기" : risk == "safe" ? "탐색" : "종료·재시작 제외");
    else out << " · " << (risk == "safe" ? "허용 후보" : risk == "confirm" ? "확인 필요" : "차단");
    if (outcome.empty() && field(a, "disabled") == true) out << (desktop ? " · 변화 없음" : " · 반복 제외");
    out << "</small>";
    const auto expected = text(a, "expected");
    if (outcome.empty() && !expected.empty()) out << "<small>예상 변화 · " << expected << "</small>";
    if (total > amount) out << "<small>누적 " << count(total) << "회</small>";
    out << "</div><span class='chip " << (amount ? "" : "idle") << "'>" << count(amount) << "회</span></li>";
}

inline void eventRow(std::ostream& out, const Json& e) {
    const auto key = text(e, "status");
    const auto label = key == "changed" ? "화면 변화" : key == "unchanged" ? "변화 없음" :
        key == "popup_closed" ? "팝업 닫힘" : key == "app_closed" ? "앱 종료 확인" :
        key == "app_minimized" ? "본창 최소화" : key == "app_maximized" ? "본창 최대화" :
        key == "app_restored" ? "본창 복원" : key == "switch_wait" ? "화면 전환 대기" :
        key == "qa_start" ? "시나리오 시작" : key == "qa_match" ? "기대 화면 일치" :
        key == "qa_failed" ? "시나리오 오류" : key == "qa_stop" ? "시나리오 중단" :
        key == "capture" ? "캡처 경로" : key == "capture_failed" ? "캡처 저장 실패" :
        key == "uniform_frame" ? "단색 캡처" : key == "profile_copy" ? "학습 자료 이전" :
        key == "mismatch" ? "화면 불일치" : key == "error" ? "오류" : key == "analysis" ? "화면 분석" :
        key == "recheck" ? "재분석" : key == "branch" ? "경로 변경" : key == "resume" ? "탐색 재개" :
        key == "manual_block" ? "누름 금지 지정" :
        key == "manual_clear" ? "사용자영역 제거" :
        key == "manual_keyboard" ? "텍스트입력 영역 지정" :
        key == "manual_next" ? "입력 후 클릭 지정" :
        key == "keyboard_next" ? "입력 후 클릭" :
        key == "keyboard_sent" ? "텍스트입력 전송" :
        key == "keyboard_held" ? "텍스트입력 보류" :
        key == "input" ? "입력 요청" : key == "done" ? "완료" : key == "stopped" ? "중지" : key;
    const bool changed = key == "changed" || key == "popup_closed";
    const bool bad = key == "qa_failed" || key == "mismatch" || key == "error" || key == "timeout" || key == "failed"
        || key == "app_closed" || key == "app_minimized" || key == "app_maximized" || key == "capture_failed";
    out << "<tr><td>" << clock(number(e, "at"), true) << "</td><td>" << text(e, "src", "—")
        << " → " << text(e, "dst", "—") << "</td><td>" << text(e, "label") << "</td><td class='end'>"
        << number(e, "speed", 1) << "×</td><td class='end'>";
    if (number(e, "ms", -1) >= 0 && (changed || key == "app_closed" || key == "app_minimized" ||
        key == "app_maximized" || key == "unchanged" || key == "mismatch"))
        out << count(number(e, "ms")) << " ms";
    else out << "—";
    out << "</td><td><span class='chip " << (bad ? "bad" : changed ? "" : "idle") << "'>"
        << label << "</span>";
    const auto detail = text(e, "detailText",text(e,"detail").c_str());
    if (!detail.empty()) out << "<small>" << detail << "</small>";
    out << "</td></tr>";
}

inline void timings(std::ostream& out, const Json& data, const Json& events) {
    const auto& timing = field(data, "timing");
    auto samples = number(timing, "samples");
    auto p50 = number(timing, "p50"), p95 = number(timing, "p95"), longest = number(timing, "max");
    const bool full = samples != 0;
    if (!full) {
        std::vector<double> times;
        for (const auto& e : events) {
            const auto k = text(e, "status");
            if ((k == "changed" || k == "popup_closed" || k == "unchanged") && number(e, "ms", -1) >= 0)
                times.push_back(number(e, "ms"));
        }
        if (times.empty()) return;
        std::sort(times.begin(), times.end());
        const auto n = times.size();
        samples = static_cast<double>(n);
        p50 = (times[(n - 1) / 2] + times[n / 2]) / 2;
        p95 = times[(n * 95 - 1) / 100];
        longest = times.back();
    }
    out << "<div class='summary flex'><span>" << (full ? "전체" : "최근") << " 표본<b>" << count(samples)
        << "건</b></span><span>중앙값<b>" << std::fixed << std::setprecision(1) << p50
        << std::defaultfloat << std::setprecision(6) << " ms</b></span><span>95백분위<b>"
        << count(p95) << " ms</b></span><span>최대<b>" << count(longest) << " ms</b></span></div>";
}

inline string render(const Json& data) {
    const auto& nodes = rows(data, "nodes");
    const auto& edges = rows(data, "edges");
    const auto& events = rows(data, "events");
    const auto shown = (std::min)(events.size(), size_t(200));
    const auto exe = text(data, "app", "대상 미지정");
    const auto app = field(data,"systemMouse")==true ? text(data,"program",exe.c_str()) : exe;
    const auto state = text(data, "state", "—"), mode = text(data, "mode");
    const auto stateName = state == "done" ? "완료" : state == "stopped" ? "중지" :
        state == "error" ? "오류" : state == "paused" ? "일시정지" : state == "running" ? "실행 중" : state;
    const bool observeOnly = field(data, "observeOnly") == true;
    const auto modeName = observeOnly ? "화면 관찰" : mode == "auto" ? "UI 탐색" : mode == "learn" ? "경로 재학습" :
        mode == "replay" ? "QA 실시" : mode;
    std::ostringstream out;
    out.imbue(std::locale::classic());
    out << R"HTML(<!doctype html>
<html lang="ko"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<meta http-equiv="Content-Security-Policy" content="default-src 'none'; img-src 'self' file:; style-src 'unsafe-inline'; base-uri 'none'; form-action 'none'">
<title>UI 테스트 · )HTML" << app << " 실행 보고서</title><style>" << style << R"HTML(</style></head><body>
<header><div class="wrap"><div class="spread"><div class="brand"><i class="mark"></i>UI 테스트 보고서</div>
<nav><a href="../flowmap.html">앱 플로우맵 ↗</a><a href="#flow">전환 목록</a><a href="#map">버튼 지도</a><a href="#events">입력 이력</a></nav></div>
<h1>)HTML" << app << "</h1><div class='flex meta'><span class='chip " << (state == "error" ? "bad" : "")
        << "'>" << stateName << "</span>";
    out << "<span>" << modeName << "</span><span>" << text(data, "started") << "</span><span>경과 "
        << clock(number(data, "elapsed")) << " / " << clock(number(data, "duration")) << "</span>";
    if (!observeOnly) {
        out << "<span>종료 배속 " << number(data, "speed", 1) << "×</span><span>기본 간격 "
            << count(number(data, "baseDelayMs", 800)) << " ms</span>";
        if (number(data, "maxInputs") > 0)
            out << "<span>입력 상한 " << count(number(data, "maxInputs")) << "회</span>";
        if (field(data, "auto") == true && number(data, "rampEvery") > 0 && number(data, "rampStep") > 0)
            out << "<span>화면 전환 " << count(number(data, "rampEvery")) << "회마다 +"
                << number(data, "rampStep") << "×</span>";
    }
    out << "</div><p class='why'>" << text(data, "reasonText",text(data,"reason").c_str())
        << "</p></div></header><main class='wrap'><div class='metrics'>";
    const auto metric = [&](const char* name, double value, bool bad = false) {
        out << "<div class='metric'>" << name << "<strong class='" << (bad && value ? "bad" : "")
            << "'>" << count(value) << "</strong></div>";
    };
    metric("화면 수", static_cast<double>(nodes.size()));
    metric("실행 입력", number(data, "actions"));
    metric("화면 변화", number(data, "changes"));
    metric("반복", number(data, "repeats"));
    const bool desktop = field(data, "systemMouse") == true;
    metric(desktop ? "종료·최소화 등 제외" : "차단", number(data, "blocked"));
    metric("오류", number(data, "errors"), true);

    size_t buttons = 0;
    std::map<string, string> names;
    for (const auto& n : nodes) {
        names[text(n, "id")] = text(n, "label");
        buttons += rows(n, "actions").size();
    }
    const auto screen = [&](const string& id) {
        return "<span class='index'>" + id + "</span>" + names[id];
    };
    out << "</div>";
    const auto& trace=field(data,"capture");
    if (desktop && trace.is_object()) {
        out << "<section><h2>창과 캡처 정보</h2><p class='dim'>" << text(trace,"title","제목 없음")
            << " · " << exe << " · 마지막 캡처 경로 <b>" << text(trace,"method","미확인")
            << "</b> · " << count(number(trace,"width")) << " × " << count(number(trace,"height"))
            << " px";
        if (field(trace,"virtualMouse").is_boolean())
            out << " · 가상마우스 " << (field(trace,"virtualMouse")==true ? "ON" : "OFF");
        out << "</p><div class='panel empty'>K1QC PID " << text(trace,"hostPid") << " / HWND " << text(trace,"hostHwnd")
            << " &nbsp;·&nbsp; 대상 PID " << text(trace,"targetPid") << " / HWND " << text(trace,"targetHwnd")
            << "<br>마지막 캡처 HWND " << text(trace,"surfaceHwnd","—")
            << " &nbsp;·&nbsp; 마지막 입력 HWND " << text(trace,"lastInputHwnd","—");
        if (field(trace,"uniformFile")=="capture_uniform.png")
            out << "<br><a href='capture_uniform.png'>첫 단색 캡처 보기</a>";
        out << "</div></section>";
    }
    const auto& trials=rows(data,"scenarios");
    if (!trials.empty()) {
        out << "<section><h2>선택한 QA 시나리오 <span class='count'>" << trials.size()
            << "개</span></h2><p class='dim'>선택한 시나리오를 무작위로 실행했습니다. 일치는 확인한 도착 화면을 기준으로 집계합니다.</p>"
               "<div class='panel table-wrap'><table><thead><tr><th>시나리오</th><th>시작</th><th>일치</th>"
               "<th>오류</th><th>중단</th></tr></thead><tbody>";
        for (const auto& trial : trials)
            out << "<tr><td>" << text(trial,"title") << "<br><small>" << text(trial,"detail") << "</small></td>"
                << "<td>" << count(number(trial,"started")) << "</td><td>" << count(number(trial,"matched"))
                << "</td><td>" << count(number(trial,"failed")) << "</td><td>"
                << count(number(trial,"interrupted")) << "</td></tr>";
        out << "</tbody></table></div></section>";
    }
    out << "<section id='flow'><h2>관측한 플로우 <span class='count'>" << edges.size()
        << "</span></h2><p class='dim'>저장된 화면 " << count(number(data, "restored"))
        << "개를 불러왔습니다. 화면 분석은 " << count(number(data, "calls"))
        << "회 수행했습니다. 관측 횟수는 이번 실행 기준이며 이전 기록이 있으면 누적 횟수도 표시합니다.</p>"
           "<div class='panel table-wrap'>";
    if (edges.empty()) out << "<p class='empty'>기록한 경로가 없습니다.</p>";
    else {
        out << "<table class='flow'><thead><tr><th>출발 화면</th><th>입력</th>"
               "<th>도착 화면</th><th class='end'>관측</th></tr></thead><tbody>";
        for (const auto& edge : edges) {
            const auto observed = number(edge, "count"), total = number(edge, "total", observed);
            out << "<tr><td>" << screen(text(edge, "src")) << "</td><td>" << text(edge, "label");
            if (field(edge, "outcome") == "popup_closed") out << "<small class='arrow'>팝업 닫힘</small>";
            else if (field(edge, "disabled") == true) out << "<small>이전 경로 · 재생 제외</small>";
            out << "</td><td><span class='arrow'>→</span>" << screen(text(edge, "dst"))
                << "</td><td class='end'>" << count(observed) << "회";
            if (total > observed) out << "<small>누적 " << count(total) << "회</small>";
            out << "</td></tr>";
        }
        out << "</tbody></table>";
    }
    out << "</div></section><section id='map'><h2>버튼 지도 <span class='count'>후보 " << buttons
        << "개</span></h2><p class='dim'>번호는 아래 목록과 연결됩니다. 좌표는 왼쪽 위 기준이며 점선은 스와이프 경로입니다. "
           "0회는 이번에 실행하지 않은 후보입니다. 보고서를 옮길 때는 PNG 파일도 같은 폴더에 두세요.</p>";
    if (nodes.empty()) out << "<div class='panel'><p class='empty'>저장된 화면이 없습니다.</p></div>";
    else {
        out << "<div class='screens'>";
        for (const auto& n : nodes) {
            out << "<article class='panel'><div class='spread'><h3>" << screen(text(n, "id"))
                << (field(n, "popup") == true ? " · 팝업" : "")
                << "</h3><small>" << number(n, "width") << " × " << number(n, "height") << " px</small></div>";
            diagram(out, n);
            const auto& actions = rows(n, "actions");
            if (actions.empty()) out << "<p class='empty'>이 화면에 기록된 입력 후보가 없습니다.</p>";
            else {
                out << "<ul>";
                size_t i = 0;
                for (const auto& a : actions) candidate(out, ++i, a, desktop);
                out << "</ul>";
            }
            out << "</article>";
        }
        out << "</div>";
    }
    out << "</section><section id='events'><h2>최근 입력 이력 <span class='count'>" << shown
        << "건</span></h2><p class='dim'>최신순 최대 200건입니다. 소요 시간은 입력 시점부터 "
           "화면이 안정되거나 대기가 끝날 때까지 측정합니다. 서버 응답 시간은 별도 계측이 필요합니다.</p>"
           "<div class='panel table-wrap'>";
    timings(out, data, events);
    if (!shown) out << "<p class='empty'>입력 이력이 없습니다.</p>";
    else {
        out << "<table class='log'><thead><tr><th>경과 시간</th><th>화면</th><th>입력</th>"
               "<th class='end'>배속</th><th class='end'>소요</th><th>결과</th></tr></thead><tbody>";
        for (size_t i = 0; i < shown; ++i) eventRow(out, events[events.size() - 1 - i]);
        out << "</tbody></table>";
    }
    out << "</div></section><footer>관측한 화면 변화만으로 업무 처리 성공이나 전체 경로 검증을 "
           "보장할 수 없습니다. 공유 전 캡처 이미지와 보고서에 민감한 정보가 없는지 확인하세요."
           "</footer></main></body></html>";
    return out.str();
}
} // namespace report_detail

inline std::string report(const nlohmann::json& data) {
    return report_detail::render(data);
}
} // namespace BOSS::Automation


#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <ctime>
#include <deque>
#include <fstream>
#include <iomanip>
#include <memory>
#include <mutex>
#include <optional>
#include <random>
#include <set>
#include <sstream>
#include <stdexcept>
#include <thread>
#include <utility>

namespace BOSS::Automation {
namespace {
using Json = nlohmann::json;
using Bytes = std::vector<unsigned char>;
using Clock = std::chrono::steady_clock;
using namespace std::chrono_literals;
namespace fs = std::filesystem;

constexpr int MaxActions = 48, Version = 4;
// Paused screenshots are a separate, temporary buffer. They never limit the learned graph.
constexpr std::size_t HistoryFrames = 120;
constexpr std::uintmax_t ProfileBytes = 256ull * 1024 * 1024;
constexpr int MapW = 80, MapH = 60, TileW = 32, TileH = 20;
constexpr int MaxCount = 1000000000;
struct End { std::string phase, reason; };

void require(bool valid, const char* error = "ERR_ENGINE_PROFILE_INVALID") {
    if (!valid) throw std::runtime_error(error);
}

std::string clean(const std::string& text, int limit = 120) {
    std::string result;
    int length = 0;
    for (unsigned char c : text) {
        if ((c & 0xc0) != 0x80 && ++length > limit) break;
        if (c < 32 || c == 127) c = ' ';
        if (c != ' ' || (!result.empty() && result.back() != ' ')) result += char(c);
    }
    if (!result.empty() && result.back() == ' ') result.pop_back();
    return result;
}

double clampSpeed(double s) {
    return std::isfinite(s) ? std::clamp(s, 1., 8.) : 1.;
}

std::string number(int n) {
    return (n < 9 ? "S00" : n < 99 ? "S0" : "S") + std::to_string(n + 1);
}

std::string stamp() {
    static std::mutex m;
    std::lock_guard<std::mutex> lock(m);
    const auto now = std::time(nullptr);
    const auto* t = std::localtime(&now);
    require(t != nullptr, "ERR_ENGINE_CLOCK");
    char result[32] = {};
    std::strftime(result, sizeof(result), "%Y-%m-%d_%H-%M-%S", t);
    return result;
}

std::string dump(const Json& j) {
    return j.dump(-1, ' ', false, Json::error_handler_t::replace);
}

void writeFile(const fs::path& path, const char* data, std::size_t size) {
    auto part = path;
    part += ".part";
    require(!fs::is_symlink(path) && !fs::is_symlink(part), "ERR_ENGINE_OUTPUT_PATH");
    if (fs::exists(part)) {
        require(fs::is_regular_file(part), "ERR_ENGINE_TEMP_PATH");
        fs::remove(part);
    }
    try {
        std::ofstream file(part, std::ios::binary | std::ios::trunc);
        file.write(data, static_cast<std::streamsize>(size));
        file.close();
        if (!file) throw fs::filesystem_error("ERR_ENGINE_WRITE_RESULT",part,std::make_error_code(std::errc::io_error));
        fs::rename(part, path);
    } catch (...) {
        std::error_code ignored;
        fs::remove(part, ignored);
        throw;
    }
}

bool isProfile(const fs::path& path) {
    return path.filename()=="flow.json" ||
        (path.extension() == ".json" && path.filename().u8string().rfind("flow_",0) == 0);
}

void writeFile(const fs::path& path, const std::string& data) {
    // Never replace a recoverable v4 graph with a file too large for its reader.
    if (isProfile(path)) require(data.size() <= ProfileBytes, "ERR_ENGINE_PROFILE_TOO_LARGE");
    writeFile(path, data.data(), data.size());
}

// A short filename only. Restore always checks the full identity separately.
std::string cacheName(const Json& identity) {
    std::uint64_t hash = 14695981039346656037ULL;
    for (unsigned char b : dump(identity)) hash = (hash ^ b) * 1099511628211ULL;
    std::ostringstream out;
    out << "flow_" << std::hex << hash << ".json";
    return out.str();
}

template<typename Source> Json parse(Source&& input) {
    // Limit nesting even for a malformed cache or untrusted analysis response.
    try {
        return Json::parse(input, [](int depth, Json::parse_event_t, Json&) {
            require(depth < 12, "ERR_ENGINE_JSON_DEPTH");
            return true;
        });
    } catch (const Json::exception&) {
        throw std::runtime_error("ERR_ENGINE_JSON_FORMAT");
    }
}

// Version describes the data format, independent of the host or target release.
std::string programKey(std::string name, bool desktop) {
    if (desktop) for (char& c : name) if (c >= 'A' && c <= 'Z') c = char(c - 'A' + 'a');
    return name;
}

bool validName(const std::string& name) {
    if (name.empty() || name.back() == '.' || name.back() == ' ' ||
        name.find_first_of("/\\:*?\"<>|") != std::string::npos) return false;
    for (unsigned char c : name) if (c < 32 || c == 127) return false;
    const auto stem = programKey(name.substr(0, name.find('.')), true);
    if (stem == "con" || stem == "aux" || stem == "nul" || stem == "prn") return false;
    return !(stem.size() == 4 && (stem.substr(0,3) == "com" || stem.substr(0,3) == "lpt") &&
             stem[3] >= '1' && stem[3] <= '9');
}

Json readStored(const fs::path& file, bool desktop) {
    require(!fs::is_symlink(file) && fs::is_regular_file(file));
    const auto size = fs::file_size(file);
    const auto limit = isProfile(file) ? ProfileBytes : (desktop ? 64u : 24u)*1024*1024;
    require(size > 0 && size <= limit);
    std::ifstream stream(file, std::ios::binary);
    if (size > 24u*1024*1024) {
        // Avoid retaining a second complete copy of a large profile during restoration.
        require(bool(stream));
        auto data = parse(stream);
        require(!stream.bad() && fs::file_size(file) == size);
        return data;
    }
    std::string s(static_cast<std::size_t>(size), '\0');
    if (!stream.read(s.data(), static_cast<std::streamsize>(size)))
        throw fs::filesystem_error("ERR_ENGINE_READ_SAVED",file,std::make_error_code(std::errc::io_error));
    return parse(s);
}

} // namespace

std::string programName(const std::string& path, bool desktop) {
    auto name = desktop ? path.substr(path.find_last_of("/\\") + 1) : path;
    if (desktop && name.size() >= 4 && programKey(name.substr(name.size()-4), true) == ".exe")
        name.resize(name.size()-4);
    return validName(name) ? name : std::string();
}

// bx261228 Keep the physical executable path out of portable profile identities.
// programName() removes the final extension exactly once, including for names like a.exe.exe.
std::string desktopLearningKey(const std::string& path, const std::string& title) {
    const auto exe=programName(path,true);
    require(!exe.empty(),"ERR_ENGINE_TARGET_NAME");
    auto label=title;
    for (auto& c : label) {
        const auto b=static_cast<unsigned char>(c);
        if (b<32 || b==127 || std::strchr("/\\:*?\"<>|",c)) c='_';
    }
    const auto first=label.find_first_not_of(' ');
    if (first==std::string::npos) return exe+".exe";
    label=label.substr(first,label.find_last_not_of(' ')-first+1);
    // A dot inside a caption can turn the prefix into a reserved device name.
    if (!validName(label+"_"+exe)) label.insert(0,"_");
    // Leave room for run folders and PNG names, without splitting a UTF-8 sequence.
    if (label.size()>96) {
        std::uint64_t hash=14695981039346656037ULL;
        for (unsigned char c : label) hash=(hash^c)*1099511628211ULL;
        size_t end=78;
        while (end && (static_cast<unsigned char>(label[end])&0xc0)==0x80) --end;
        std::ostringstream suffix;
        suffix << '_' << std::hex << hash;
        label.resize(end);
        label+=suffix.str();
    }
    return label+"_"+exe+".exe";
}

fs::path programDirectory(const fs::path& root, const std::string& name, bool desktop) {
    require(!root.empty() && validName(name) && !fs::is_symlink(root), "ERR_ENGINE_PROGRAM_NAME");
    auto dir = root / fs::u8path(name);
    if (desktop && fs::is_directory(root) && !fs::exists(dir)) {
        const auto key = programKey(name, true);
        for (const auto& e : fs::directory_iterator(root))
            if (programKey(e.path().filename().u8string(), true) == key) { dir = e.path(); break; }
    }
    require(!fs::is_symlink(dir) && (!fs::exists(dir) || (fs::is_directory(dir) &&
            fs::canonical(dir).parent_path() == fs::canonical(root))), "ERR_ENGINE_PROGRAM_PATH");
    return dir;
}

fs::path sizeDirectory(const fs::path& programDir, int width, int height) {
    require(width>=64 && width<=16384 && height>=64 && height<=16384,"ERR_ENGINE_TARGET_SIZE");
    require(!programDir.empty() && !fs::is_symlink(programDir) &&
            (!fs::exists(programDir) || fs::is_directory(programDir)), "ERR_ENGINE_PROGRAM_PATH");
    const auto dir=programDir/(std::to_string(width)+"x"+std::to_string(height));
    require(!fs::is_symlink(dir) && (!fs::exists(dir) || (fs::is_directory(dir) &&
            fs::canonical(dir).parent_path()==fs::canonical(programDir))), "ERR_ENGINE_PROGRAM_PATH");
    return dir;
}

namespace {
fs::path desktopProfile(const fs::path& root,const std::string& key,int width,int height,bool sized) {
    const auto app=programDirectory(root,programName(key,true),true);
    return sized ? sizeDirectory(app,width,height) : app;
}

std::string profileOwner(const fs::path& dir,bool sized) {
    return (sized ? dir.parent_path() : dir).filename().u8string();
}

void groupRecords(const fs::path& root, bool desktop, const std::string& name, bool moving) {
    if (root.empty() || fs::is_symlink(root) || !fs::is_directory(root)) return;
    const auto selected = programKey(name, desktop);
    std::vector<std::pair<fs::file_time_type,fs::path>> caches;
    std::vector<fs::path> runs;
    const auto options = moving ? fs::directory_options::none : fs::directory_options::skip_permission_denied;
    for (const auto& e : fs::directory_iterator(root,options)) {
        if (e.is_symlink()) continue;
        const auto& p = e.path();
        if (e.is_directory()) {
            if (fs::is_regular_file(p/"report.html") && !fs::is_symlink(p/"report.html") &&
                fs::is_regular_file(p/"result.json")) runs.push_back(p);
        } else if (p.extension() == ".json" && p.filename().u8string().rfind("flow_",0) == 0 &&
                   e.is_regular_file()) caches.emplace_back(e.last_write_time(),p);
    }
    // Prefer a current portable profile, then the newest compatible install path.
    std::sort(caches.rbegin(), caches.rend());
    for (const auto& entry : caches) try {
        const auto& file = entry.second;
        // Our v4 writer puts identity before nodes. Only read the small header
        // on subsequent starts, even when the original graph spans many MB.
        std::ifstream in(file, std::ios::binary);
        std::string header(8192, '\0');
        in.read(header.data(), static_cast<std::streamsize>(header.size()));
        if (!in.is_open() || in.bad())
            throw fs::filesystem_error("ERR_ENGINE_READ_LEGACY",file,std::make_error_code(std::errc::io_error));
        header.resize(static_cast<size_t>(in.gcount()));
        in.close();
        auto end = header.find(",\"nodes\":");
        if (end == std::string::npos) continue;
        const auto old = parse(header.substr(0,end) + "}").at("identity");
        if (old.at("version") != Version || old.at("sample") != false ||
            file.filename() != cacheName(old) || (desktop ?
            (old.at("input") != "system-mouse" || old.at("explorer") != "popup-v1") :
            old.contains("input"))) continue;
        const auto app = programName(old.at("app").get<std::string>(), desktop);
        const auto key = programKey(app, desktop);
        if (app.empty() || (!selected.empty() && key != selected)) continue;
        auto id = old;
        id["app"] = key;
        const auto dest = programDirectory(root,app,desktop) / cacheName(id);
        if (fs::is_symlink(dest) || (!moving && fs::exists(dest))) continue;
        auto db = readStored(file,desktop);
        if (db.at("version") != Version || db.at("identity") != old ||
            !db.at("nodes").is_array() || db.at("nodes").empty() ||
            !db.at("speed").is_number()) continue;
        db["identity"] = id;
        fs::create_directory(dest.parent_path());
        if (!fs::exists(dest)) writeFile(dest,dump(db));
        if (moving) {
            // Remove a redundant path-based file only after verifying the portable
            // copy. Keep a divergent old graph with its program, outside playback.
            if (readStored(dest,desktop) == db) fs::remove(file);
            else {
                const auto prior = dest.parent_path() / ("previous_" + file.filename().u8string());
                if (!fs::exists(prior) && !fs::is_symlink(prior)) fs::rename(file,prior);
            }
        }
    } catch (const fs::filesystem_error&) {
        // Publishing an empty profile after an I/O failure would prevent a retry.
        if (moving) throw;
    } catch (const Json::exception&) {
        // Unrecognized data stays in the original location.
    } catch (const std::runtime_error&) {}
    for (const auto& run : runs) try {
        if (fs::canonical(run).parent_path() != fs::canonical(root)) continue;
        const auto data = readStored(run/"result.json",desktop);
        const auto exe = data.at("app").get<std::string>();
        if (data.value("sample",false) || !validName(exe)) continue;
        const auto app = programName(exe,desktop);
        if (app.empty() || (!selected.empty() && programKey(app,desktop) != selected)) continue;
        const auto dir = programDirectory(root,app,desktop);
        if (dir == run || fs::exists(dir/"report.html")) continue;
        fs::create_directory(dir);
        auto dest = dir / run.filename();
        for (int i = 1; i <= 10000 && (fs::exists(dest) || fs::is_symlink(dest)); ++i)
            dest = dir / (run.filename().u8string() + "_" + std::to_string(i));
        // Move the entire run so relative PNG links remain valid.
        if (!fs::exists(dest) && !fs::is_symlink(dest)) fs::rename(run,dest);
    } catch (const fs::filesystem_error&) {
        if (moving) throw;
    } catch (const Json::exception&) {
    } catch (const std::runtime_error&) {
        // Leave unreadable or locked reports available in the flat history.
    }
}

} // namespace

void migrateStorage(const fs::path& root, bool desktop, const std::string& name) {
    groupRecords(root,desktop,name,false);
}

void prepareStorage(const fs::path& root, const fs::path& legacy, bool desktop) {
    static std::mutex upgrade;
    std::lock_guard<std::mutex> lock(upgrade);
    require(!root.empty() && !fs::is_symlink(root) && !fs::is_symlink(root.parent_path()),
            "ERR_ENGINE_DATA_PATH");
    if (fs::exists(root)) {
        require(fs::is_directory(root) && fs::canonical(root).parent_path() == fs::canonical(root.parent_path()),
                "ERR_ENGINE_DATA_OPEN");
        return; // A missing program directory is a reset, never an import request.
    }
    fs::create_directories(root.parent_path());
    if (legacy.empty() || !fs::exists(legacy)) {
        fs::create_directory(root);
        return;
    }
    // Refuse redirected legacy trees. Do not scan other sites or other views.
    for (auto dir = legacy; dir != root.parent_path(); dir = dir.parent_path()) {
        require(dir.has_relative_path() && !fs::is_symlink(dir) && fs::is_directory(dir) &&
                fs::canonical(dir).parent_path() == fs::canonical(dir.parent_path()), "ERR_ENGINE_LEGACY_PATH");
    }
    groupRecords(legacy,desktop,{},true);
    // Stage only program directories. A failed move can resume on the next launch.
    // Unidentified reports and invalid records stay in their original location.
    auto stage = legacy.parent_path() / root.filename();
    stage += ".moving";
    require(!fs::is_symlink(stage), "ERR_ENGINE_MIGRATION_PATH");
    fs::create_directory(stage);
    require(fs::canonical(stage).parent_path() == fs::canonical(legacy.parent_path()), "ERR_ENGINE_MIGRATION_PATH");
    std::vector<fs::path> programs;
    for (const auto& entry : fs::directory_iterator(legacy)) {
        if (entry.is_symlink() || !entry.is_directory()) continue;
        const auto& dir = entry.path();
        if (fs::exists(dir/"report.html") || fs::exists(dir/"result.json") ||
            !validName(dir.filename().u8string()) || fs::canonical(dir).parent_path() != fs::canonical(legacy)) continue;
        // Keep unrelated and incomplete folders out of the program list.
        for (const auto& item : fs::directory_iterator(dir)) {
            if (item.is_symlink()) continue;
            const auto& path = item.path();
            const bool profile = item.is_regular_file() && path.extension() == ".json" &&
                path.filename().u8string().rfind("flow_",0) == 0;
            if (profile || (item.is_directory() && fs::is_regular_file(path/"report.html"))) {
                programs.push_back(dir);
                break;
            }
        }
    }
    for (const auto& dir : programs) {
        const auto dest = stage / dir.filename();
        require(!fs::exists(dest) && !fs::is_symlink(dest), "ERR_ENGINE_MIGRATION_CONFLICT");
        fs::rename(dir,dest);
    }
    fs::rename(stage,root);
    // Only remove empty legacy directories. Other automation views are untouched.
    std::error_code ec;
    for (auto dir = legacy; dir != root.parent_path(); dir = dir.parent_path())
        if (!fs::is_empty(dir,ec) || ec || !fs::remove(dir,ec) || ec) break;
}

namespace {
std::string hex(const Bytes& bytes) {
    static constexpr char digits[] = "0123456789abcdef";
    std::string result;
    result.reserve(bytes.size() * 2);
    for (auto b : bytes) {
        result += digits[b >> 4];
        result += digits[b & 15];
    }
    return result;
}

Bytes unhex(const Json& j, std::size_t size) {
    auto digit = [](char c) {
        if (c >= '0' && c <= '9') return c - '0';
        require(c >= 'a' && c <= 'f');
        return 10 + c - 'a';
    };
    const auto& s = j.get_ref<const std::string&>();
    require(s.size() == size * 2);
    Bytes out(size);
    for (std::size_t i = 0; i < size; ++i)
        out[i] = static_cast<unsigned char>(digit(s[2*i]) * 16 + digit(s[2*i+1]));
    return out;
}

// Average RGB blocks. Pad offscreen portions of a button patch with black.
Bytes reduce(const Image& image, int x0, int y0, int w, int h, int tw, int th) {
    Bytes out;
    out.reserve(3 * tw * th);
    for (int row = 0; row < th; ++row) {
        const int y = y0 + row * h / th;
        const int endY = std::max(y + 1, y0 + (row + 1) * h / th);
        for (int col = 0; col < tw; ++col) {
            const int x = x0 + col * w / tw;
            const int endX = std::max(x + 1, x0 + (col + 1) * w / tw);
            const int area = (endX - x) * (endY - y);
            int r = 0, g = 0, b = 0;
            for (int j = std::max(0, y); j < std::min(endY, image.height); ++j) {
                if (x >= image.width || endX <= 0) break;
                auto p = image.rgb.data() + (j * image.width + std::max(0, x)) * 3;
                for (int i = std::max(0, x); i < std::min(endX, image.width); ++i) {
                    r += *p++; g += *p++; b += *p++;
                }
            }
            for (int v : {r, g, b}) out.push_back(static_cast<unsigned char>((v + area / 2) / area));
        }
    }
    return out;
}

Bytes fingerprint(const Image& im) {
    return reduce(im, 0, 0, im.width, im.height, MapW, MapH);
}

// Reports can identify a restored screen without copying its pixel grid or
// relying on a session-local S number. This never changes the v4 replay key.
std::string flowScreenKey(const Bytes& fp) {
    std::uint64_t key = 14695981039346656037ULL;
    for (auto b : fp) key = (key ^ b) * 1099511628211ULL;
    return std::to_string(key);
}

Bytes patch(const Image& im, int x, int y) {
    return reduce(im, x-42, y-26, 84, 52, TileW, TileH);
}

bool matches(const Bytes& a, const Bytes& b, bool local = false) {
    if (a.empty() || a.size() != b.size()) return false;
    int total = 0, changed = 0, strong = 0;
    for (std::size_t i = 0; i < a.size(); i += 3) {
        const int r = std::abs(a[i] - b[i]), g = std::abs(a[i+1] - b[i+1]), bl = std::abs(a[i+2] - b[i+2]);
        total += r + g + bl;
        int gray = (299*r + 587*g + 114*bl + 500) / 1000;
        if (gray >= (local ? 28 : 24) && ++changed > (local ? 6 : 14)) return false;
        if (!local && gray >= 70 && ++strong > 4) return false;
    }
    return total < (local ? 6.*TileW*TileH : 1.8*MapW*MapH);
}

// Conservative second filter. It cannot prove the semantic safety of a gesture.
bool risky(const std::string& text) {
    std::string key;
    for (std::size_t i = 0; i < text.size();) {
        unsigned c = static_cast<unsigned char>(text[i++]);
        if (c >= 128) {
            const std::size_t start = i-1;
            int n = c >= 240 ? 3 : c >= 224 ? 2 : 1;
            c &= (1U << (6-n)) - 1;
            while (n-- && i < text.size()) c = (c << 6) | (text[i++] & 63);
            if (c >= 0xff01 && c <= 0xff5e) c -= 0xfee0;
            else {
                if ((c >= 0xac00 && c <= 0xd7af) || (c >= 0x3400 && c <= 0x9fff))
                    key.append(text, start, i-start);
                continue;
            }
        }
        if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
        if (c >= 'a' && c <= 'z') key += char(c);
    }
    static const char* terms[] = {
        "결제","주문","송금","구매","삭제","로그인","로그아웃","지우기","초기화","탈퇴","확정","동의",
        "전송","가입","공유","발송","출력","신청","접수","구독","저장","환불","제출","인증","설치",
        "권한","허용","판매","등록","비밀번호","승인","계정","계좌","인쇄","종료","외부","장바구니",
        "취소처리","현금","돈통","전화걸기","발신","주문서","서명","입금","출금","정산","취소승인",
        "pay","order","checkout","send","transfer","submit","signin","signout","login","logout",
        "exit","purchase","allow","grant","install","delete","save","confirm","erase","remove","reset",
        "subscribe","share","buy","print","password","authorize","upload","account","billing","charge",
        "refund","credential","post","cancel","cash","cart","call","approve","permission",
        "削除","支払","購入","送信","注文","決済","課金","支付","购买","删除"
    };
    for (const auto* term : terms) if (key.find(term) != std::string::npos) return true;
    return false;
}

int integer(const Json& value, int fallback = -1) {
    if (value.is_number_unsigned()) {
        const auto u = value.get<std::uint64_t>();
        if (u <= MaxCount) return static_cast<int>(u);
    } else if (value.is_number_integer()) {
        const auto i = value.get<std::int64_t>();
        if (i >= 0 && i <= MaxCount) return static_cast<int>(i);
    }
    return fallback;
}

// Keep point-only entries byte-for-byte compatible with the v4 cache validator.
void writeBounds(Json& out, const Action& a) {
    if (a.right <= a.left || a.bottom <= a.top) return;
    out["left"] = a.left;
    out["top"] = a.top;
    out["right"] = a.right;
    out["bottom"] = a.bottom;
}

struct Candidate : Action {
    // User rules overlay learned control semantics. Changing scope must not
    // destroy the underlying route or weaken an automatic window protection.
    BlockScope scope = BlockScope::None;
    Action region;
    bool verify = false;
    bool backdrop = false; // A verified dim region, independent of an owned HWND.
    bool covered = false; // Session-only controls behind a detected inline panel.
    std::string outcome;
    std::string scenario; // Model-proposed title only. Never interpreted as an action or destination.
    Bytes startPatch, endPatch;
    int dst = -1, count = 0, total = 0;
    // A gesture can be interrupted or change to an unexpected screen. Only
    // confirmed transitions contribute to the observation count on an edge.
    int observed = 0, lifetime = 0;
    // Preserve earlier destinations in the run report. Only the latest verified
    // edge is used for routing and written back to the replay cache.
    std::map<int,std::pair<int,int>> history;
    void retire() {
        if (dst < 0) return;
        auto& counts = history[dst];
        counts.first += observed;
        counts.second += lifetime;
        dst = -1;
        observed = lifetime = 0;
    }
    bool disabled = false, minimize = false, maximize = false;
    void exclude(bool isMinimize, bool isMaximize = false) {
        retire();
        verify = false;
        disabled = false;
        risk = "block";
        minimize = isMinimize;
        maximize = !isMinimize && isMaximize;
    }
    bool eligible() const {
        return scope==BlockScope::None && !verify && (risk=="safe" || risk=="dismiss");
    }
    bool allowed() const { return eligible() && !disabled && !covered; }
    bool same(const Candidate& a) const {
        return kind == a.kind && x == a.x && y == a.y && x2 == a.x2 && y2 == a.y2;
    }
    Json serialize(bool cache) const {
        Json out = {{"label",label},{"kind",kind},{"risk",risk},{"expected",expected},
                    {"x",x},{"y",y},{"x2",x2},{"y2",y2},{"disabled",disabled},{"total",total}};
        writeBounds(out, *this);
        if (minimize) out["minimize"] = true;
        if (maximize) out["maximize"] = true;
        if (dst >= 0) {
            out["dst"] = number(dst);
            out["lifetime"] = lifetime;
        }
        if (cache) {
            if (verify) out["verify"] = true;
            out["patch"] = hex(startPatch);
            if (kind == "swipe") out["endPatch"] = hex(endPatch);
        } else {
            out["count"] = count;
            if (!scenario.empty()) out["scenario"] = scenario;
            if (!outcome.empty()) out["outcome"] = outcome;
            if (scope!=BlockScope::None) {
                out["risk"]="block";
                out["disabled"]=false;
                out.erase("dst");
                out.erase("lifetime");
                if (outcome.empty() || outcome=="popup_closed")
                    out["outcome"]=scope==BlockScope::Program ? "program_blocked" : "user_blocked";
            }
        }
        return out;
    }
};

std::string compactControl(const std::string& text) {
    std::string result;
    for (auto c : text) {
        if (c == ' ' || c == '-' || c == '_') continue;
        result += c >= 'A' && c <= 'Z' ? char(c + 'a' - 'A') : c;
    }
    return result;
}

// A caption command is distinct from collapsing an in-app panel, scrolling or downloading.
bool minimizeCommand(const Action& a, bool popup) {
    if (a.kind != "tap") return false;
    const auto label = compactControl(a.label), expected = compactControl(a.expected);
    static const char* commands[] = {
        "본창최소화","메인창최소화","프로그램최소화","앱최소화","minimizemainwindow",
        "minimisemainwindow","minimizeapp","minimiseapp"
    };
    for (const auto* word : commands)
        if (label == word || expected == word) return true;
    if (popup) return false;
    static const char* captions[] = {
        "최소화","최소화버튼","창최소화","창최소화버튼","윈도우최소화","윈도우최소화버튼",
        "작업표시줄로최소화","minimize","minimise","minimizebutton","minimisebutton",
        "minimizewindow","minimisewindow","windowminimize","windowminimise","minimizetotaskbar","最小化"
    };
    for (const auto* word : captions) if (label == word || expected == word) return true;
    return false;
}

// Match window commands, not zooming a document, product image or map.
bool maximizeCommand(const Action& a, bool popup) {
    if (popup || a.kind != "tap") return false;
    const auto label = compactControl(a.label), expected = compactControl(a.expected);
    static const char* captions[] = {
        "최대화","최대화버튼","최대화/복원","창최대화","창최대화버튼","창을최대화","창확대",
        "윈도우최대화","윈도우최대화버튼","본창최대화","메인창최대화","앱최대화","프로그램최대화",
        "화면최대화","전체화면","전체화면버튼","전체화면전환","전체화면으로전환","전체화면모드","전체모드",
        "maximize","maximise","maximizebutton","maximisebutton","maximizewindow","maximisewindow",
        "windowmaximize","windowmaximise","maximizemainwindow","maximisemainwindow","maximize/restore",
        "fullscreen","fullscreenbutton","togglefullscreen","enterfullscreen","最大化","全画面","フルスクリーン"
    };
    for (const auto* word : captions) if (label == word || expected == word) return true;
    return false;
}

//bx261222 Distinguish closing an inner surface from terminating the whole app.
// Business operations are ordinary test inputs in the desktop explorer.
std::string desktopRole(const Action& a, const std::string& role, int width, int height, bool popup = false) {
    const auto label = compactControl(a.label);
    const auto expected = compactControl(a.expected);
    const bool x = label == "x" || label == "×" || label == "✕" || label == "✖";
    const int side = std::clamp(std::min(width, height) / 12, 22, 96);
    const auto titleClose = [&](int px, int py) {
        return py < side && (px >= width - side || (px < side &&
            (x || label == "닫기" || label == "close" || label == "창닫기")));
    };
    const bool title = titleClose(a.x, a.y) || titleClose(a.x2, a.y2);
    if (!popup && title) return "block";
    static const char* ends[] = {
        "앱종료","앱닫기","어플종료","어플리케이션종료","애플리케이션종료",
        "프로그램종료","프로그램닫기","프로그램끝내기","프로그램재시작","앱재시작",
        "메인창닫기","전체창닫기","시스템종료","컴퓨터종료","pc종료","앱끝내기","프로그램나가기",
        "quitapp","exitapp","closeapp","closemainwindow","exitprogram","closeprogram",
        "앱다시시작","프로그램다시시작","restartprogram","apprestart",
        "terminateapp","restartapp","アプリ終了","退出应用","关闭应用"
    };
    for (const auto* word : ends)
        if (label.find(word) != std::string::npos || expected.find(word) != std::string::npos) return "block";
    // A dialog can mention server changes when opened or dismissed. Only
    // the actual switch command commits it and may restart the application.
    static const char* switchCommands[] = {
        "서버변경","서버전환","서버변경버튼","서버변경확인","서버변경적용",
        "changeserver","switchserver","serverchange","serverswitch"
    };
    for (const auto* word : switchCommands)
        if (label == word) return "block";
    if (role == "exit" || label == "종료" || label == "종료버튼" || label == "끝내기" ||
        label == "종료확인" || label == "종료승인" || label == "종료하기" ||
        label == "quit" || label == "exit" || label == "종료(x)" || expected == "종료" ||
        label == "재시작" || label == "restart" || expected == "재시작" || expected == "restart") return "block";
    if (a.kind == "tap" && (role == "dismiss" || x || label == "취소" || label == "닫기" ||
        label == "취소버튼" || label == "뒤로" || label == "뒤로가기" || label == "이전" ||
        label == "cancel" || label == "dismiss" || label == "close" || label == "back" ||
        (popup && (label.find("창닫기") != std::string::npos || label.find("대화상자닫기") != std::string::npos)) ||
        label.find("패널닫기") != std::string::npos || label.find("팝업닫기") != std::string::npos))
        return "dismiss";
    return title ? "block" : "safe";
}

//bx261222 A panel close needs an outlined square, an isolated X and a header rule
// below it. Do not infer a dismiss action from a bare X, a keypad or title controls.
std::vector<Action> panelCloses(const Image& im, int masked) {
    const int w=im.width, h=im.height;
    if (w<64 || h<64 || w>16384 || h>16384 || masked<0 || masked>=h ||
        im.rgb.size()!=std::size_t(w)*h*3) return {};
    const auto gray=[&](int x,int y) {
        const auto p=im.rgb.data()+3*(y*w+x);
        return (p[0]+2*p[1]+p[2])/4;
    };
    std::vector<Action> out;
    for (int t=std::max(masked+1,im.popup?1:h/16);t<h-18;++t) {
        const auto edge=[&](int x) {return gray(x,t)-gray(x,t-1);};
        for (int x=1;x<w-1;) {
            const int a=x++, delta=edge(a);
            if (std::abs(delta)<36) continue;
            const int s=delta>0?1:-1;
            while (x<w-1 && s*edge(x)>=30) ++x;
            const int n=x-a, mid=t+n/2;
            if (n<15 || n>96 || mid>=h) continue;
            int l=a, r=x;
            while (l>1 && a-l<=n/4 && s*(gray(l,mid)-gray(l-1,mid))<30) --l;
            while (r<w-1 && r-x<=n/4 && s*(gray(r-1,mid)-gray(r,mid))<30) ++r;
            const int d=r-l, b=t+d, cx=l+d/2, cy=t+d/2;
            if (d<18 || d>96 || l<2*d || a-l>n/4 || r-x>n/4 || b+2>=h ||
                (!im.popup && (t<d || (w-r<d && t<2*d)))) continue;
            const int bg=gray(cx,t+d/6);
            const auto ink=[&](int u,int v) {return s*(gray(u,v)-bg)>=35;};
            bool ok=ink(cx,cy);
            for (int i=d/5;ok && i<d-d/5;i+=d/6)
                ok=ink(l+i,t) && ink(l+i,b-1) && ink(l,t+i) && ink(r-1,t+i);
            for (int j=0;ok && j<=d/5;++j) {
                const int u=l+(d-1)/2-j, v=t+(d-1)/2-j;
                ok=ink(u,v) && ink(cx+j,v) && ink(u,cy+j) && ink(cx+j,cy+j);
            }
            for (int j=d/7;ok && j<=d/3;++j)
                ok=!ink(cx-j,cy) && !ink(cx+j,cy) && !ink(cx,cy-j) && !ink(cx,cy+j);
            if (!ok || std::any_of(out.begin(),out.end(),[&](const Action& other) {
                return cx>=other.left && cx<other.right && cy>=other.top && cy<other.bottom;
            })) continue;
            for (int y=b+1;y<std::min(h,b+d/2);++y) {
                const int sign=gray(cx,y)>gray(cx,y-1)?1:-1;
                bool rule=true;
                for (int i=cx;i>=cx-2*d;--i)
                    if (sign*(gray(i,y)-gray(i,y-1))<32) {rule=false;break;}
                if (!rule) continue;
                out.push_back({im.popup?"팝업 닫기":"패널 닫기","tap","dismiss","이전 화면",cx,cy,cx,cy,l,t,r,b});
                if (out.size()>=4) return out;
                break;
            }
        }
    }
    return out;
}

//bx261222 Some custom window captions use a download-shaped minimize icon.
// Require the boxed arrow, the adjacent diagonal resize icon and a contrasting
// close X on the same title strip. Never classify a lone arrow or a popup.
std::optional<Action> captionMinimize(const Image& im, int masked, std::optional<Action>& maximizeBox) {
    maximizeBox.reset();
    const int w = im.width, h = im.height;
    if (im.popup || w < 128 || h < 64 || w > 16384 || h > 16384 || masked < 0 ||
        im.rgb.size() != std::size_t(w)*h*3) return {};
    const auto gray = [&](int x, int y) {
        const auto p = im.rgb.data() + 3*(y*w+x);
        return (p[0]+2*p[1]+p[2])/4;
    };
    for (int t=masked+1; t<=std::min(96,h/6); ++t) {
        const auto edge = [&](int x) {return gray(x,t)-gray(x,t-1);};
        for (int x=std::max(w/2,w-576); x<w-1;) {
            const int start=x++, delta=edge(start);
            if (std::abs(delta)<60) continue;
            const int sign=delta>0?1:-1;
            while (x<w-1 && sign*edge(x)>=45) ++x;
            const int n=x-start, mid=t+n/2;
            if (n<16 || n>96 || mid>=h) continue;
            int l=start, r=x;
            while (l>1 && start-l<n/4 && sign*(gray(l,mid)-gray(l-1,mid))<45) --l;
            while (r<w-1 && r-x<n/4 && sign*(gray(r-1,mid)-gray(r,mid))<45) ++r;
            const int d=r-l;
            if (d<22 || d>96 || t>d || t+d>h || w-l<3*d || w-l>6*d) continue;
            const int bg=gray(l+d/4,t+d/4);
            const auto ink = [&](int u,int v) {return sign*(gray(l+u,t+v)-bg)>60;};
            bool box=true;
            for (int i=d/4; i<=3*d/4; i+=d/8)
                box=box && ink(0,i) && ink(d-1,i) && ink(i,0) && ink(i,d-1);
            if (!box) continue;
            // Sample in fractions of the measured button side, independent of screen DPI.
            const auto mark = [&](int offset,int u,int v) {
                return ink(offset + u*d/100, v*d/100);
            };
            if (!mark(0,50,25) || !mark(0,50,40) || !mark(0,50,60) ||
                !mark(0,40,50) || !mark(0,60,50) || mark(0,30,45) || mark(0,70,45) ||
                !mark(0,25,75) || !mark(0,50,75) || !mark(0,75,75)) continue;
            for (int step=d; step<=3*d/2; ++step) {
                if (!mark(step,37,47) || !mark(step,60,50) || !mark(step,66,20) ||
                    !mark(step,30,80) || mark(step,25,25) || mark(step,75,75)) continue;
                for (int last : {2*step,3*step}) {
                    if (l+last+d>w || w-(l+last+d)>d) continue;
                    if (mark(last,50,50) || mark(last,30,30) || mark(last,70,30) ||
                        mark(last,30,70) || mark(last,70,70) || !mark(last,50,15) ||
                        !mark(last,15,50) || !mark(last,85,50) || !mark(last,50,85)) continue;
                    const int cx=l+d/2, cy=t+d/2;
                    // The same verified strip identifies the adjacent diagonal arrow.
                    maximizeBox = Action{"창 최대화","tap","block","",cx+step,cy,cx+step,cy,l+step,t,r+step,t+d};
                    return Action{"창 최소화","tap","block","",cx,cy,cx,cy,l,t,r,t+d};
                }
            }
        }
    }
    return {};
}

// A normalized fingerprint alone cannot distinguish a dialog from its owner.
struct Surface {
    int width = 0, height = 0;
    bool popup = false;
    int depth = 0;
    bool valid() const {
        return width >= 64 && height >= 64 && width <= 16384 && height <= 16384
            && (popup ? depth > 0 && depth <= 32 : depth == 0);
    }
    bool operator==(const Surface& other) const {
        return width == other.width && height == other.height && popup == other.popup && depth == other.depth;
    }
};

struct Node {
    Surface surface;
    bool rechecked = false, backdropChecked = false;
    std::string label = "미분석";
    std::string idleReason; // Current analysis only, never carried across profiles or runs.
    Bytes fp;
    std::vector<Candidate> actions;
    std::optional<Action> minimizeBox, maximizeBox;
    bool ready = false;
    bool captured = false, captureFailed = false;
};

//bx261222 A learned outcome belongs to the source screen, never to the name "X",
// a run-local screen number, the HWND or the position of the window on the desktop.
struct ScreenOutcomes {
    Surface surface;
    Bytes fp;
    std::vector<std::pair<Action,std::string>> taps;
};

bool sameTap(const Action& a, const Action& b) {
    if (a.kind != "tap" || b.kind != "tap") return false;
    if (std::abs(a.x-b.x) <= 5 && std::abs(a.y-b.y) <= 5) return true;
    return b.left <= a.x && a.x < b.right && b.top <= a.y && a.y < b.bottom &&
           a.left <= b.x && b.x < a.right && a.top <= b.y && b.y < a.bottom;
}

// A new analysis can return a point where a previous one supplied a button box.
// Use the recorded box in this case, without merging separate neighbouring controls.
bool sameRecordedInput(const Action& a, const Action& b) {
    if (a.kind == "swipe" && b.kind == "swipe")
        return a.x == b.x && a.y == b.y && a.x2 == b.x2 && a.y2 == b.y2;
    if (a.kind != "tap" || b.kind != "tap") return false;
    if (sameTap(a,b)) return true;
    const bool aBox = a.right > a.left, bBox = b.right > b.left;
    if (aBox == bBox) return false;
    const auto& box = aBox ? a : b;
    const auto& point = aBox ? b : a;
    return point.x >= box.left && point.x < box.right && point.y >= box.top && point.y < box.bottom
        && std::abs(point.x-box.x) <= 24 && std::abs(point.y-box.y) <= 24;
}

//bx261223 Keep explicit app-wide exclusions outside the per-size/mask route
// cache. The red rectangle belongs to the target client, never to the desktop.
struct ProgramBlock {
    int width, height;
    bool popup;
    int left, top, right, bottom;

    bool operator==(const ProgramBlock& b) const {
        return width==b.width && height==b.height && popup==b.popup &&
               left==b.left && top==b.top && right==b.right && bottom==b.bottom;
    }
    static ProgramBlock from(const Surface& s, const Action& a) {
        if (a.right > a.left && a.bottom > a.top)
            return {s.width,s.height,s.popup,a.left,a.top,a.right,a.bottom};
        // Point-only detections use the same visible fallback as the review card.
        const double scale = std::min({1.,1440./s.width,1080./s.height});
        const int unit = std::clamp(int(std::round(std::min(s.width,s.height)*scale))/220,2,5);
        const int radius = int(std::ceil(8*unit/scale));
        return {s.width,s.height,s.popup,std::max(0,a.x-radius),std::max(0,a.y-radius),
                std::min(s.width,a.x+radius),std::min(s.height,a.y+radius)};
    }
    bool applies(const Surface& s) const {
        // An owned dialog has a different coordinate origin from its owner.
        return popup==s.popup && (!popup || (width==s.width && height==s.height));
    }
    Action box(const Surface& s) const {
        const int l=left*s.width/width, t=top*s.height/height;
        const int r=(right*s.width+width-1)/width, b=(bottom*s.height+height-1)/height;
        return {"","tap","block","",(l+r)/2,(t+b)/2,0,0,l,t,r,b};
    }
    bool contains(const Surface& s, int x, int y) const {
        if (!applies(s) || x<0 || y<0 || x>=s.width || y>=s.height) return false;
        return left*s.width < (x+1)*width && x*width < right*s.width &&
               top*s.height < (y+1)*height && y*height < bottom*s.height;
    }
    bool hits(const Surface& s, const Action& a) const {
        return a.kind!="back" && (contains(s,a.x,a.y) || (a.kind=="swipe" && contains(s,a.x2,a.y2)));
    }
};

// bx261224 An embedded app can draw a modal in the same client (e.g. Running
// Devices). An owned HWND already has a separate coordinate space. Never
// extrapolate outside that window or treat the emulator's black bars as a tap.
struct InlinePanel {
    int left,top,right,bottom;
    bool contains(int x,int y) const {
        return left<=x && x<right && top<=y && y<bottom;
    }
};

int brightness(const Image& im,int x,int y) {
    const auto* rgb=im.rgb.data()+3*(y*im.width+x);
    return (77*rgb[0]+150*rgb[1]+29*rgb[2])>>8;
}

std::optional<InlinePanel> inlinePanel(const Image& im,int masked) {
    const int w=im.width,h=im.height;
    if (im.popup || w<240 || h-masked<160) return {};
    // Collect horizontal slices of a bright central panel. Rounded corners,
    // text and icons may interrupt the outline. Do not require a bottom gap.
    struct Slice {int l,r,y;};
    std::vector<Slice> rows;
    const int dx=std::max(1,w/180),dy=std::max(1,(h-masked)/120);
    for (int y=masked+dy/2;y<h;y+=dy) {
        int l=w,r=0,light=0;
        for (int x=dx/2;x<w;x+=dx) if (brightness(im,x,y)>=160) {
            l=std::min(l,x);
            r=x+1;
            ++light;
        }
        if (l<w/10 || r>w-w/10 || r-l<w/6 || std::abs(l+r-w)>w/5 ||
                light*dx*3<(r-l)*2) continue;
        rows.push_back({l,r,y});
    }
    if (rows.size()<12) return {};
    const auto median=[&](int Slice::*edge) {
        std::vector<int> values;
        for (const auto& row:rows) values.push_back(row.*edge);
        std::sort(values.begin(),values.end());
        return values[values.size()/2];
    };
    const int l=median(&Slice::l),r=median(&Slice::r);
    int t=h,b=0,aligned=0;
    for (const auto& row:rows) {
        if (std::abs(row.l-l)>3*dx || std::abs(row.r-r)>3*dx) continue;
        t=std::min(t,row.y);b=std::max(b,row.y+1);++aligned;
    }
    if (b-t<std::max(52,(h-masked)/6) || aligned*dy*3<(b-t)*2 ||
            t>masked+(h-masked)*2/3 || b<masked+(h-masked)/3) return {};

    // A plain white page between dark window gutters is not evidence of a
    // dimmer. Look for faint underlying UI on both sides, or an inset card
    // with the same dim backing visible above and below it.
    bool texture=true;
    for (int side:{0,1}) {
        const int start=side?r+3*dx:3*dx, end=side?w-3*dx:l-3*dx;
        int total=0,bright=0,different=0;
        if (end<=start) return {};
        const int level=brightness(im,(start+end)/2,(t+b)/2);
        for (int y=t;y<b;y+=dy) for (int x=start;x<end;x+=dx) {
            const int value=brightness(im,x,y);
            ++total;
            if (value>105) ++bright;
            else if (std::abs(value-level)>=12) ++different;
        }
        if (bright*50>total) return {};
        if (different*40<total) texture=false;
    }
    if (!texture) {
        const int gap=std::max(10,(h-masked)/12);
        if (t-masked<gap || h-b<=gap) return {};
        const int value=brightness(im,l/2,(t+b)/2);
        if (value<16 || value>95) return {};
        for (int y:{t-gap,b+gap})
            for (int x=l;x<r;x+=dx)
                if (std::abs(brightness(im,x,y)-value)>10) return {};
    }
    return InlinePanel{l,t,r,b};
}

// Require a sizeable quiet patch, well away from edges, known controls and
// underlying text. Use the same test again on the live frame just before input.
bool clearBackdrop(const Image& im,const InlinePanel& panel,const Node& node,int x,int y) {
    const int rx=std::clamp(im.width/24,17,64),ry=std::clamp(im.height/24,14,42);
    if (x-rx<im.width/20 || x+rx>=im.width-im.width/20 ||
        y-ry<panel.top || y+ry>=panel.bottom ||
        (x+rx>=panel.left && x-rx<panel.right)) return false;
    for (const auto& a:node.actions) {
        if (a.backdrop) continue;
        const auto box=ProgramBlock::from(node.surface,a);
        if (x+rx>=box.left && x-rx<box.right && y+ry>=box.top && y-ry<box.bottom) return false;
    }
    const int base=brightness(im,x,y);
    if (base<12 || base>98) return false;
    for (int j=y-ry;j<=y+ry;++j) for (int i=x-rx;i<=x+rx;++i) {
        const auto* rgb=im.rgb.data()+3*(j*im.width+i);
        if (std::abs(brightness(im,i,j)-base)>8 ||
                std::max({rgb[0],rgb[1],rgb[2]})-std::min({rgb[0],rgb[1],rgb[2]})>22) return false;
    }
    return true;
}

// Keep manually drawn rectangles independent of the route file. A paused
// screen may not have been analyzed yet, or may belong to a read-only replay.
struct ScreenBlock {
    ProgramBlock area;
    int depth, mask;
    Bytes fp;
    Bytes tile{}; // Optional blank button patch for the post-input click only.
    bool applies(const Node& node, int topMask) const {
        return mask==topMask && depth==node.surface.depth && area.width==node.surface.width &&
               area.height==node.surface.height && area.popup==node.surface.popup && matches(fp,node.fp);
    }
    // Older full-client captures had black rows at the top. A matching
    // unmasked suffix may only *prohibit* a click, never authorize one.
    // Leave the stored fingerprint and all full-screen cache identities intact.
    bool prohibits(const Node& node,int topMask) const {
        if (mask==topMask) return applies(node,topMask);
        if (topMask!=0 || mask<=0 || mask>50 || area.width!=node.surface.width ||
            area.height!=node.surface.height || depth!=node.surface.depth ||
            area.popup!=node.surface.popup || fp.size()!=MapW*MapH*3 || fp.size()!=node.fp.size())
            return false;
        // A boundary bin may contain a mixture of visible and black pixels.
        const int hidden=area.height*mask/100;
        const int first=(hidden*MapH+area.height-1)/area.height;
        const auto offset=first*MapW*3;
        return std::equal(fp.begin()+offset,fp.end(),node.fp.begin()+offset);
    }
    bool operator==(const ScreenBlock& b) const {
        return area==b.area && depth==b.depth && mask==b.mask && fp==b.fp && tile==b.tile;
    }
};

struct ProgramBlocks {
    std::vector<ProgramBlock> all;
    std::vector<ScreenBlock> local;
    std::vector<ScreenBlock> keyboard, next;
    // Display/edit recovery only. A focus tint on the saved K fields may
    // split a learned screen into two images. Never relax the input preflight.
    bool visible(const ScreenBlock& rule,const Node& n,int mask) const {
        if (rule.applies(n,mask)) return true;
        const auto& a=rule.area;
        if (rule.mask!=mask || rule.depth!=n.surface.depth || a.width!=n.surface.width ||
            a.height!=n.surface.height || a.popup!=n.surface.popup ||
            rule.fp.size()!=MapW*MapH*3 || n.fp.size()!=rule.fp.size()) return false;
        // Only a difference inside fields from the same blank picture is
        // eligible for recovery. Exclusions stay tied to their own screen.
        std::vector<const ProgramBlock*> fields;
        for (const auto& k:keyboard)
            if (k.mask==mask && k.depth==rule.depth && k.area.width==a.width &&
                k.area.height==a.height && k.area.popup==a.popup && k.fp==rule.fp)
                fields.push_back(&k.area);
        if (fields.empty() || fields.size()>32) return false;
        int changed=0;
        for (int y=0;y<MapH;++y) for (int x=0;x<MapW;++x) {
            const int i=(y*MapW+x)*3;
            if (rule.fp[i]==n.fp[i] && rule.fp[i+1]==n.fp[i+1] && rule.fp[i+2]==n.fp[i+2]) continue;
            if (++changed>MapW*MapH/5) return false;
            if (std::none_of(fields.begin(),fields.end(),[&](const ProgramBlock* f) {
                return (x+1)*a.width/MapW>f->left && x*a.width/MapW<f->right &&
                       (y+1)*a.height/MapH>f->top && y*a.height/MapH<f->bottom;
            })) return false;
        }
        return true;
    }

    bool operator==(const ProgramBlocks& b) const {
        return all==b.all && local==b.local && keyboard==b.keyboard && next==b.next;
    }
    bool operator!=(const ProgramBlocks& b) const { return !(*this==b); }
};
constexpr auto BlockFile = "blocked_regions.json";
constexpr std::size_t MaxBlocks = 1024;

ProgramBlocks readBlocks(const fs::path& dir, bool sized, const std::string& copiedFrom={}) {
    const auto file = dir / BlockFile;
    require(!fs::is_symlink(file), "ERR_ENGINE_BLOCK_PATH");
    if (!fs::exists(file)) return {};
    ProgramBlocks blocks;
    try {
        const auto data = readStored(file,true);
        const auto& rows = data.at("regions");
        const auto owner=programKey(profileOwner(dir,sized),true);
        // A same-sized popup in another owner profile is not the same rule.
        if (sized) require(data.at("clientSize")==dir.filename().u8string());
        const bool copied=!sized && !copiedFrom.empty() && data.at("app")==copiedFrom && copiedFrom!=owner;
        require(data.at("version")==1 && (data.at("app")==owner || copied) &&
                rows.is_array() && rows.size()<=MaxBlocks);
        const auto area = [](const Json& row) {
            ProgramBlock b{integer(row.at("width")),integer(row.at("height")),row.at("popup").get<bool>(),
                           integer(row.at("left")),integer(row.at("top")),integer(row.at("right")),integer(row.at("bottom"))};
            require(Surface{b.width,b.height,b.popup,b.popup?1:0}.valid() &&
                    b.left>=0 && b.top>=0 && b.left<b.right && b.top<b.bottom &&
                    b.right<=b.width && b.bottom<=b.height);
            return b;
        };
        for (const auto& row : rows) blocks.all.push_back(area(row));
        auto remaining=MaxBlocks-rows.size();
        const auto loadScreenAreas=[&](const char* key, std::vector<ScreenBlock>& dest) {
            if (!data.contains(key)) return;
            const auto& local = data.at(key);
            require(local.is_array() && local.size()<=remaining);
            remaining-=local.size();
            for (const auto& row : local) {
                const auto b=area(row);
                const int depth=integer(row.at("depth")), mask=integer(row.at("mask"));
                require(Surface{b.width,b.height,b.popup,depth}.valid() && mask>=0 && mask<=50 &&
                        b.top>=b.height*mask/100);
                dest.push_back({b,depth,mask,unhex(row.at("fp"),MapW*MapH*3)});
                if (&dest==&blocks.next && row.contains("buttonPatch"))
                    dest.back().tile=unhex(row.at("buttonPatch"),TileW*TileH*3);
            }
        };
        loadScreenAreas("screenRegions",blocks.local);
        loadScreenAreas("keyboardRegions",blocks.keyboard);
        loadScreenAreas("nextRegions",blocks.next);
        if (copied) {
            // Only a copy already placed in this selected folder. Keep the original untouched.
            auto converted=data;
            converted["app"]=owner;
            require(readStored(file,true)==data);
            writeFile(file,dump(converted));
        }
    } catch (const std::exception&) {
        throw std::runtime_error("ERR_ENGINE_RULES_INVALID");
    }
    return blocks;
}

void saveBlocks(const fs::path& dir, bool sized, const ProgramBlocks& blocks) {
    require(blocks.all.size()+blocks.local.size()+blocks.keyboard.size()+blocks.next.size()<=MaxBlocks, "ERR_ENGINE_RULE_LIMIT");
    const auto area = [](const ProgramBlock& b) -> Json {
        return {{"width",b.width},{"height",b.height},{"popup",b.popup},
                {"left",b.left},{"top",b.top},{"right",b.right},{"bottom",b.bottom}};
    };
    Json data={{"version",1},{"app",programKey(profileOwner(dir,sized),true)},{"regions",Json::array()}};
    if (sized) data["clientSize"]=dir.filename().u8string();
    for (const auto& b : blocks.all) data["regions"].push_back(area(b));
    const auto writeAreas=[&](const char* key, const std::vector<ScreenBlock>& areas) {
        for (const auto& b : areas) {
            auto row=area(b.area);
            row.update({{"depth",b.depth},{"mask",b.mask},{"fp",hex(b.fp)}});
            if (!b.tile.empty()) row["buttonPatch"]=hex(b.tile);
            data[key].push_back(std::move(row));
        }
    };
    writeAreas("screenRegions",blocks.local);
    writeAreas("keyboardRegions",blocks.keyboard);
    writeAreas("nextRegions",blocks.next);
    writeFile(dir/BlockFile,dump(data));
}

bool programBlocked(const ProgramBlocks& blocks, const Surface& s, const Action& a) {
    for (const auto& b : blocks.all) if (b.hits(s,a)) return true;
    return false;
}

// Apply current exclusions even to controls merged from runs before the decision.
int markProgramBlocks(Json& nodes, const ProgramBlocks& blocks) {
    int added=0;
    if (!blocks.all.empty()) for (auto& row : nodes) {
        const Surface s{integer(row.at("width")),integer(row.at("height")),row.value("popup",false)};
        if (s.width<64 || s.width>16384 || s.height<64 || s.height>16384) continue;
        for (auto& a : row.at("actions")) {
            Action input;
            input.kind=a.at("kind").get<std::string>();
            input.x=integer(a.at("x")); input.y=integer(a.at("y"));
            input.x2=integer(a.at("x2")); input.y2=integer(a.at("y2"));
            if (!programBlocked(blocks,s,input)) continue;
            if (a.at("risk")!="block") ++added;
            a["risk"]="block";
            a["outcome"]="program_blocked";
        }
    }
    return added;
}

// BEGIN K1QC MAP
// Build one portable view from completed records. No extra database, file://
// fetches, absolute paths, or changes to the graph used to drive the mouse.
inline Json mapData(const fs::path& dir, bool desktop, bool sized) {
    using std::string;
    const auto program = profileOwner(dir,sized);
    if (sized) require(desktop && !fs::is_symlink(dir.parent_path()),"ERR_ENGINE_FLOW_PATH");
    require(validName(program) && !fs::is_symlink(dir) && fs::is_directory(dir) &&
            fs::canonical(dir).parent_path() == fs::canonical(dir.parent_path()), "ERR_ENGINE_FLOW_PATH");
    const auto base = fs::canonical(dir);
    const auto app = programKey(program, desktop);
    Json nodes = Json::array(), links = Json::array();
    int runs = 0, skipped = 0;
    string updated;
    std::vector<string> folders;
    for (const auto& entry : fs::directory_iterator(dir,fs::directory_options::skip_permission_denied)) {
        std::error_code ec;
        if (entry.is_symlink(ec) || ec) { ++skipped; continue; }
        if (!entry.is_directory(ec) || ec) continue;
        const auto name = entry.path().filename().u8string();
        if (name.empty() || name.size() > 128 ||
            name.find_first_not_of("0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ-_") != string::npos ||
            fs::canonical(entry.path(),ec) != base / entry.path().filename() || ec) { ++skipped; continue; }
        if (fs::exists(entry.path()/"result.json",ec) && !ec) folders.push_back(name);
    }
    // Sequence numbers such as _10 must sort after _9 for equal timestamps.
    std::sort(folders.begin(),folders.end(),[](const string& a,const string& b){
        if (a.size() >= 20 && b.size() >= 20 && a.compare(0,20,b,0,20)==0 && a.size()!=b.size())
            return a.size()<b.size();
        return a<b;
    });
    const auto regular = [](const fs::path& file) {
        std::error_code ec;
        return !fs::is_symlink(file,ec) && !ec && fs::is_regular_file(file,ec) && !ec;
    };
    const auto count = [](const Json& row, const char* key) {
        return row.contains(key) ? std::max(0,integer(row.at(key))) : 0;
    };
    const auto total = [&](int before, const Json& row) {
        // "total" includes prior sessions. Only "count" belongs to this run.
        return std::min(MaxCount,std::max(before+count(row,"count"),count(row,"total")));
    };
    struct Screen {
        string signature;
        std::map<string,int> positions;
        std::map<std::pair<int,int>,int> edges;
    };
    std::vector<Screen> screens;
    std::map<string,int> signatures, layouts;
    struct Row {
        string id, signature, layout;
        Json node;
        std::vector<string> positions;
        std::vector<int> buttons;
        int index = -1;
    };
    for (const auto& name : folders) {
        const auto run = dir / name;
        std::vector<Row> rows;
        std::map<string,int> indices;
        Json data;
        try {
            data = readStored(run/"result.json",desktop);
            if (sized) require(data.at("clientSize")==dir.filename().u8string());
            const string owner = data.contains("program") ? data.at("program").get<string>() :
                programName(data.at("app").get<string>(),desktop);
            // Old reports copied by the operator keep their original timestamps and metadata.
            // Only accept legacy EXE-only results inside a matching Title_EXE folder.
            const auto previous=programKey(owner,desktop);
            const bool legacy=!sized && desktop && !data.contains("capture") && data.value("systemMouse",false) &&
                !previous.empty() && previous==programKey(programName(data.value("app",""),true),true) &&
                app.size()>previous.size()+1 && app.compare(app.size()-previous.size()-1,std::string::npos,"_"+previous)==0;
            require((previous==app || legacy) && !data.value("sample",false));
            const auto& records = data.at("nodes");
            const int mask = data.contains("mask") ? integer(data.at("mask")) : 0;
            require(records.is_array() && mask>=0 && mask<=50 && data.at("edges").is_array() &&
                    data.at("edges").size() <= std::uint64_t(records.size())*MaxActions*records.size());
            const string reportFile = regular(run/"report.html") ? name+"/report.html" : "";
            for (const auto& rec : records) {
                Row r;
                r.id = rec.at("id").get<string>();
                require(report_detail::validScreenId(r.id) &&
                        indices.emplace(r.id,static_cast<int>(rows.size())).second);
                const int w = integer(rec.at("width")), h = integer(rec.at("height"));
                const bool popup = rec.value("popup",false), ready = rec.value("ready",true);
                const int depth = rec.contains("depth") ? integer(rec.at("depth")) : (popup ? 1 : 0);
                const auto& buttons = rec.at("actions");
                require(Surface{w,h,popup,depth}.valid() && buttons.is_array() && buttons.size()<=MaxActions);
                const auto title = clean(rec.value("label",string()));
                const string png = r.id+".png";
                const bool shot = rec.value("capture",string())==png && regular(run/png);
                r.node = {{"width",w},{"height",h},{"popup",popup},{"ready",ready},{"label",title},
                          {"actions",Json::array()},{"capture",shot ? name+"/"+png : ""},{"report",reportFile}};
                const string scope = std::to_string(w)+"x"+std::to_string(h)+"/"+std::to_string(depth)+
                    "/"+std::to_string(mask)+"/";
                const string key = rec.value("screenKey",string());
                if (!key.empty()) {
                    require(key.size()<=20 && key.find_first_not_of("0123456789")==string::npos);
                    r.signature = scope+key;
                }
                Json geometry = Json::array();
                for (const auto& a : buttons) {
                    const auto kind = a.at("kind").get<string>();
                    const int x = integer(a.at("x")), y = integer(a.at("y"));
                    const int u = kind=="swipe" ? integer(a.at("x2")) : x;
                    const int v = kind=="swipe" ? integer(a.at("y2")) : y;
                    require((kind=="tap" || kind=="swipe" || kind=="back") &&
                            x>=0 && y>=0 && x<w && y<h && u>=0 && v>=0 && u<w && v<h);
                    const string label = clean(a.at("label").get<string>());
                    const string pos = dump(Json::array({kind,x,y,u,v}));
                    r.positions.push_back(pos);
                    geometry.push_back({pos,label});
                    Json action = {{"label",label},{"x",x},{"y",y},{"x2",u},{"y2",v},{"kind",kind},
                        {"risk",clean(a.value("risk",string("safe")))},{"disabled",a.value("disabled",false)},
                        {"expected",clean(a.value("expected",string()))},{"outcome",clean(a.value("outcome",string()))},
                        {"minimize",a.value("minimize",false)},{"maximize",a.value("maximize",false)},
                        {"total",total(0,a)}};
                    if (a.contains("left") && a.contains("top") && a.contains("right") && a.contains("bottom")) {
                        const int l=integer(a.at("left")), t=integer(a.at("top"));
                        const int b=integer(a.at("bottom")), right=integer(a.at("right"));
                        if (l>=0 && l<=x && t>=0 && t<=y && x<right && right<=w && y<b && b<=h)
                            action.update({{"left",l},{"top",t},{"right",right},{"bottom",b}});
                    }
                    r.node["actions"].push_back(std::move(action));
                }
                // Legacy reports have no fingerprint. Only reconcile a full,
                // unambiguous screen label + labelled control geometry match.
                if (ready && !title.empty() && !geometry.empty()) {
                    std::sort(geometry.begin(),geometry.end());
                    r.layout = scope+dump(Json::array({title,geometry}));
                }
                rows.push_back(std::move(r));
            }
        } catch (const std::exception&) { ++skipped; continue; }
        ++runs;
        updated = name.substr(0,19);
        std::set<int> usedInRun;
        for (auto& r : rows) {
            const auto hit = signatures.find(r.signature), old = layouts.find(r.layout);
            if (hit!=signatures.end()) r.index = hit->second;
            else if (old!=layouts.end() && old->second>=0 &&
                    (r.signature.empty() || screens[old->second].signature.empty())) r.index = old->second;
            // Two different nodes in one run cannot collapse on label/geometry alone.
            if (usedInRun.count(r.index)) r.index=-1;
            if (r.index<0) {
                r.index = static_cast<int>(screens.size());
                screens.emplace_back();
                Json node = r.node;
                node["id"] = number(r.index);
                node["actions"] = Json::array();
                nodes.push_back(std::move(node));
            }
            usedInRun.insert(r.index);
            auto& screen = screens[r.index];
            auto& node = nodes[r.index];
            if (!r.signature.empty()) {
                screen.signature = r.signature;
                signatures.emplace(r.signature,r.index);
            }
            if (!r.layout.empty()) {
                auto inserted = layouts.emplace(r.layout,r.index);
                if (inserted.first->second!=r.index) inserted.first->second = -1;
            }
            if (r.node["capture"]!="") {
                node["capture"] = r.node["capture"];
                node["report"] = r.node["report"];
            }
            if (r.node["ready"]==true) {
                node["ready"] = true;
                node["label"] = r.node["label"];
            }
            auto& actions = node["actions"];
            for (std::size_t j=0; j<r.positions.size(); ++j) {
                const auto pos = screen.positions.emplace(r.positions[j],static_cast<int>(actions.size()));
                const int slot = pos.first->second;
                r.buttons.push_back(slot+1);
                auto& action = r.node["actions"][j];
                if (!pos.second) {
                    auto& prev = actions[slot];
                    action["total"] = total(count(prev,"total"),data["nodes"][indices.at(r.id)]["actions"][j]);
                    // A manual exclusion must not replace an observed main-window outcome.
                    const auto known = [](const Json& result) {
                        return result=="app_closed" || result=="app_minimized" || result=="app_maximized";
                    };
                    if (known(prev["outcome"])) {
                        action["outcome"] = prev["outcome"];
                        action["minimize"] = prev["minimize"];
                        action["maximize"] = prev["maximize"];
                        action["risk"] = "block";
                    }
                    prev = std::move(action);
                } else actions.push_back(std::move(action));
            }
        }
        for (const auto& edge : data["edges"]) {
            if (!edge.is_object() || !edge.contains("src") || !edge.at("src").is_string() ||
                !edge.contains("dst") || !edge.at("dst").is_string()) continue;
            const auto src=indices.find(edge.at("src").get<string>()), dst=indices.find(edge.at("dst").get<string>());
            if (src==indices.end() || dst==indices.end() || src==dst) continue;
            const auto& a=rows[src->second];
            const auto& b=rows[dst->second];
            const auto& buttons=data["nodes"][src->second]["actions"];
            int pos = count(edge,"button");
            if (!edge.contains("button")) {
                // Older result.json files only named the button. Resolve a
                // duplicate label using the recorded destination, never a guess.
                int matchesLabel=0, matchesDst=0, same=0;
                for (std::size_t j=0; j<buttons.size(); ++j) {
                    const auto& item = buttons[j];
                    if (!edge.contains("label") || item.at("label")!=edge.at("label")) continue;
                    ++matchesLabel;
                    same = static_cast<int>(j)+1;
                    if (item.contains("dst") && item.at("dst")==b.id) { ++matchesDst; pos=same; }
                }
                if (matchesLabel==1) pos=same;
                else if (matchesDst!=1) continue;
            }
            if (pos<=0 || pos>static_cast<int>(a.buttons.size()) || total(0,edge)<=0) continue;
            const int button = a.buttons[pos-1];
            auto& routes = screens[a.index].edges;
            const auto slot = routes.emplace(std::make_pair(button,b.index),static_cast<int>(links.size()));
            if (slot.second) links.push_back({{"src",nodes[a.index]["id"]},{"dst",nodes[b.index]["id"]},
                                             {"button",button},{"total",0},{"disabled",false}});
            auto& link = links[slot.first->second];
            link["total"] = total(count(link,"total"),edge);
            link["disabled"] = edge.contains("disabled") && edge.at("disabled")==true;
        }
    }
    if (desktop) markProgramBlocks(nodes,readBlocks(dir,sized));
    for (auto& link : links) {
        const auto id=link.at("src").get<std::string>();
        const auto& button=nodes.at(std::stoul(id.substr(1))-1).at("actions").at(integer(link.at("button"))-1);
        if (button.at("risk")=="block") link["disabled"]=true;
    }
    return {{"tablet",!desktop},{"program",program},{"runs",runs},{"skipped",skipped},{"updated",updated},
            {"nodes",std::move(nodes)},{"edges",std::move(links)}};
}


// bx261223 K1QC. Inert JSON and static markup keep the generated map usable offline.
std::string flowDocument(const Json& model) {
    const auto data = dump(model);
    std::string html;
    html.reserve(data.size()+41000);
    html += R"k1MAP(<!doctype html>
<html lang="ko"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,viewport-fit=cover">
<meta http-equiv="Content-Security-Policy" content="default-src 'none'; style-src 'unsafe-inline'; img-src 'self' file: data:; script-src 'unsafe-inline'; base-uri 'none'; form-action 'none'; object-src 'none'">
<title>K1QC 플로우맵</title>
<style>
*{box-sizing:border-box}
:root{--ink:#14273b;--soft:#5b6c80;--line:#dde4eb;--mint:#58e4c7;--teal:#007f74;--red:#cc3858;--blue:#495dcf;--gold:#b96605;--head:64px;--side:270px;--shadow:0 4px 18px #243d6010,0 1px 3px #233d5d12}
body{margin:0;overflow:hidden;background:#f1f5f9;color:var(--ink);font:14px/1.45 "Segoe UI","Malgun Gothic","Apple SD Gothic Neo","Noto Sans CJK KR",sans-serif;font-variant-numeric:tabular-nums;user-select:none;-webkit-user-select:none;-webkit-tap-highlight-color:transparent}
button,input,a{font:inherit;color:inherit}
button,a{cursor:pointer;touch-action:manipulation;text-decoration:none}
button{border:0;background:none;padding:0}
button:hover,a:hover{background:#f0f5f8}
button:focus-visible,input:focus-visible,a:focus-visible{outline:3px solid #008a9b;outline-offset:1px}
[hidden]{display:none!important}
.row,header,.tools,.tabbar,.mapLabel,.sideTop{display:flex;align-items:center}
.row{gap:8px}.flex{flex:1;min-width:0}
.trunc{white-space:nowrap;text-overflow:ellipsis;overflow:hidden;min-width:0}
.ico{width:19px;height:19px;flex-shrink:0;fill:none;stroke:currentColor;stroke-linejoin:round;stroke-linecap:round;stroke-width:1.7}
.icon{width:34px;height:34px;border-radius:7px;display:inline-grid;place-items:center;flex:none}
header{height:var(--head);background:#161e2b;color:#f8fbff;padding:0 22px;gap:20px;position:relative;z-index:5}
.logo{display:flex;align-items:center;font-size:21px;gap:10px;font-weight:650;letter-spacing:.6px}
.logo svg{width:29px;height:29px;color:var(--mint)}
.vline{height:22px;width:1px;background:#ffffff30}
.mapLabel{gap:12px;min-width:0;flex:1}
#program{font-size:17px;font-weight:600}
.mapLabel small{color:#a7bacf;white-space:nowrap;font-size:13px}
.metrics{display:flex;align-items:center;gap:22px;color:#b8c7d9;white-space:nowrap;font-size:13px}
.metrics b{margin-left:6px;color:white;font-size:16px;font-weight:600}
.metrics #links{color:var(--mint)}
header button:hover{background:#354356}
#timestamp{font-size:12px;color:#bbcad9;white-space:nowrap}
#board{position:fixed;inset:var(--head) 0 0;overflow:hidden;background-color:#eff3f8;background-image:radial-gradient(circle,#c0cbda 1px,transparent 1.1px);background-size:22px 22px;touch-action:none;cursor:grab;outline:0}
#board.drag,#board.drag *{cursor:grabbing!important}
#world,#linksLayer{position:absolute;top:0;left:0;width:0;height:0;overflow:visible;transform-origin:0 0}
#world{will-change:transform}
.card{position:absolute;background:#fff;border-radius:13px;box-shadow:0 0 0 1.6px #b9c7d6,0 5px 15px #1a335218;transition:opacity .13s,box-shadow .15s}
.card.active{box-shadow:0 0 0 4px #008a7f,0 0 0 9px #00a59628,0 6px 24px #26435d1a;z-index:3}
.card.related{box-shadow:0 0 0 3px #3387b6,0 0 0 7px #3387b61f}
.card.fade{opacity:.35}
.card>.bar{height:50px;padding:0 14px;gap:11px;cursor:move;border-radius:13px 13px 0 0;font-size:18px;font-weight:bold;letter-spacing:-.2px}
.card .bar:hover{background:#f1faf9}
.sid{font:600 13px/1.5 ui-monospace,Consolas,monospace;letter-spacing:0;background:#e7eff8;color:#325b84;padding:3px 7px;border-radius:6px}
.card .sid{font-size:16px}
.dialog .sid{color:#6047b4;background:#eeeafe}
.badge{background:#f2f4f7;font-size:13px;color:#53667c;border-radius:5px;font-weight:600;padding:3px 6px;white-space:nowrap}
.dialog .badge{color:#654eab;background:#f0ecfc}
.shot{position:relative;overflow:visible;width:100%;background:#e3eaf3;border-radius:0 0 13px 13px;cursor:crosshair}
.shot img,.missing{position:absolute;inset:0;width:100%;height:100%;border-radius:inherit;pointer-events:none}
.missing{display:grid;place-items:center;background:repeating-linear-gradient(135deg,#f1f4f8,#f1f4f8 7px,#eaf0f5 7px,#eaf0f5 10px);color:#51657e;font-weight:bold}
.missing span{padding:7px 13px;background:#ffffffeb;border-radius:8px}
.local,.wires{pointer-events:none;position:absolute;top:0;left:0;overflow:visible}
#linksLayer{height:1px;width:1px}
.path{color:var(--teal)}
.path.return{color:var(--blue)}
.path.old{color:#996532}
.path .line{fill:none;stroke:currentColor;stroke-width:3.6}
.path .halo{fill:none;stroke:white;stroke-width:7;opacity:.79}
.path .hit{stroke:transparent;stroke-width:19;fill:none;pointer-events:stroke;cursor:pointer}
.path.old .line{stroke-dasharray:8 6}
.path.muted{opacity:.12}.path.hot{opacity:1}
.path.hot .line{stroke-width:5}.path.hot .halo{stroke-width:10}
.path .arrow{fill:currentColor;stroke:#fff;stroke-width:1.3;paint-order:stroke fill}
.path.hot .arrow{stroke-width:4}
.local .stem{stroke:#f8fcff;stroke-width:3;fill:none}
.local .core{stroke:#193a56;stroke-width:1.4;fill:none}
.local .dot{fill:#102336;stroke:white;stroke-width:1.5}
.num,.keyDot{--color:#50637c;background:var(--color);color:white;border-radius:100px;font-weight:700;flex:none;display:inline-grid;place-items:center}
.to{--color:#007d70}.blocked{--color:var(--red)}.check{--color:var(--gold)}.back{--color:var(--blue)}
.num{position:absolute;z-index:2;transform:translate(-50%,-50%);width:28px;height:28px;border:2px solid white;box-shadow:0 2px 4px #081b3559;font-size:15px;line-height:1;padding:0;font-family:Arial,sans-serif}
.num:hover,.num.on,.num.hover{background:var(--color);box-shadow:0 0 0 4px #10223a,0 0 0 6px white;z-index:5}
.num.hover,.num.on{transform:translate(-50%,-50%) scale(1.1)}
.keyDot{width:24px;height:24px;font-size:12px}
#board.clean .num,#board.clean .local,#board.clean .wires,#board.clean .outline{display:none}
.outline{position:absolute;border:2px solid #fff046;outline:2px solid #10305488;background:#fff04629;pointer-events:none}
.panel{background:#fff;border:1px solid #d4dde7;box-shadow:var(--shadow);border-radius:14px}
#rail{position:fixed;left:18px;top:calc(var(--head) + 18px);z-index:4;width:var(--side);display:flex;flex-direction:column;max-height:calc(100% - var(--head) - 36px);overflow:hidden}
.sideTop{font-weight:700;font-size:16px;gap:9px;padding:14px 12px 12px 17px;flex:none}
#expand{position:fixed;left:18px;top:calc(var(--head) + 18px);width:42px;height:42px;z-index:3}
#find{padding:0 14px 12px;flex:none}
.search{display:flex;align-items:center;gap:7px;padding-left:10px;background:#f3f6fa;border:1px solid #e4eaf1;border-radius:8px;color:#637891}
.search:focus-within{outline:2px solid var(--teal)}
#q{border:none;outline:0;min-width:0;width:100%;padding:8px 8px 8px 0;font-size:13px;background:transparent;color:var(--ink);user-select:text}
.tabbar{margin:11px 0 0;gap:3px;padding:3px;background:#edf2f6;border-radius:8px}
.tabbar button{flex:1;padding:5px 0;color:#5c6f82;font-size:12px;font-weight:600;border-radius:6px}
.tabbar button[aria-pressed=true]{box-shadow:0 1px 3px #20375721;background:#fff;color:#113a54}
#list{padding:5px 7px;overflow:auto;min-height:48px;border-top:1px solid var(--line);overscroll-behavior:contain;scrollbar-width:thin}
#list button.item{border-radius:8px;display:flex;width:100%;align-items:center;text-align:left;gap:9px;padding:11px 8px;font-size:13px;font-weight:600}
.item:not(.dialog) .ico{color:#7890a5}.item.dialog .ico{color:#7363b2}
#list .item.sel{background:#dff5f1;color:#04665d}
)k1MAP";
    html += R"k1MAP(#list .item .sid{font-size:12px;padding:2px 5px}
#list .item .alert{width:7px;height:7px;border-radius:50%;background:#ea9b29;flex:none}
#list .item .alert.bad{background:var(--red)}
.mini{color:var(--soft);font-size:12px;line-height:1.55;font-weight:400}
#legend{border-top:1px solid var(--line);padding:14px 17px;display:grid;grid-template-columns:1fr 1fr;gap:9px;color:#445872;font-size:12px}
#legend .keyDot{width:10px;height:10px}
#legend .lineKey{width:16px;border-top:2px dashed #996532}
#legend .row{gap:7px}
#detail{padding:0 16px 15px}
#detail h2{margin:0 0 6px;font-size:17px;overflow-wrap:anywhere}
#detail .row{flex-wrap:wrap;margin-top:9px}
#detail a,#detail button{font-size:12px;font-weight:600;color:#06685f;padding:5px 9px;border-radius:7px;background:#e1f6f2}
#detail a:hover,#detail button:hover{background:#bff0e7}
#detail .note{color:#a95512;background:#fff4e3;padding:6px 9px;margin-top:9px;font-size:12px;line-height:1.6;border-radius:6px}
.action{border-radius:9px;margin:2px 0;padding:3px}
.action.sel{background:#e7f6f4}
.action button{padding:7px;display:flex;align-items:center;gap:10px;text-align:left;width:100%;font-weight:600;border-radius:7px;font-size:13px;overflow-wrap:anywhere}
.action button.jump{width:calc(100% - 34px);margin:0 0 4px 34px;padding:5px 8px;background:#edf4f8;font-size:12px;color:#125a6a}
.action button.jump:hover{background:#c8e7eb}
.action .expected{margin:0 10px 7px 40px;font-size:12px;color:#51627a;overflow-wrap:anywhere}
#toolsWrap{position:fixed;bottom:18px;left:calc(var(--side) + 54px);right:18px;pointer-events:none;display:flex;justify-content:center;z-index:3}
body.fold #toolsWrap{left:18px}
.tools{padding:6px;gap:3px;border-radius:13px;pointer-events:auto;max-width:100%}
.tools .vline{height:21px;background:var(--line);margin:0 4px;flex:none}
#pct{font:600 13px/1.4 "Segoe UI",sans-serif;min-width:54px;height:32px;border-radius:6px}
.tools [aria-pressed=true]{background:#dff5ef;color:#007562}
.tools [aria-pressed=true]:hover{background:#c6ede6}
#tip{position:fixed;z-index:9;pointer-events:none;max-width:min(344px,85vw);border-radius:9px;background:#101e30f5;color:white;font-size:13px;padding:10px 14px;white-space:pre-line;overflow-wrap:anywhere;box-shadow:0 4px 12px #051a3840}
#overview{position:fixed;right:18px;bottom:18px;width:156px;height:99px;z-index:2;padding:4px;border-radius:11px;cursor:crosshair;touch-action:none}
#guide{position:fixed;z-index:3;right:18px;top:calc(var(--head) + 18px);max-width:calc(100vw - 36px);padding:17px 22px;line-height:2.15;font-size:13px}
#guide strong{font-size:15px}
#guide kbd{font:12px sans-serif;border:1px solid var(--line);border-radius:5px;padding:2px 5px;margin-right:5px;background:#f5f8fa}
#alert{background:#fdf2de;color:#975008;font-size:12px;padding:9px 16px}
#empty{position:absolute;left:50%;top:48%;transform:translate(-50%,-50%);font-weight:600;color:#4f677e}
@media(max-width:1080px){#overview,#timestamp,header>.vline:nth-last-of-type(2){display:none}}
@media(max-width:790px){:root{--head:54px;--side:min(278px,86vw)}header{gap:10px;padding:0 12px}.logo{font-size:16px;gap:6px}.logo svg{width:22px;height:22px}#program{font-size:15px}.metrics,.mapLabel small,.desktop{display:none}#rail{top:calc(var(--head) + 10px);left:10px;max-height:calc(100% - var(--head) - 82px)}#expand{top:calc(var(--head) + 10px);left:10px}#toolsWrap,body.fold #toolsWrap{bottom:12px;left:6px;right:6px}.tools{gap:1px;padding:4px}.tools .vline{margin:0 2px}.tools .icon{width:32px}#pct{min-width:48px}}
@media(max-height:575px){#legend,#overview{display:none}#rail{bottom:12px;overflow:auto}#list{min-height:110px}.sideTop{padding:8px 10px}}
</style>
</head><body>
<header>
<div class="logo"><svg viewBox="0 0 32 32" fill="none" aria-hidden="true"><path d="M3 10V6Q3 3 6 3H10M22 3H26Q29 3 29 6V10M29 22V26Q29 29 26 29H22M10 29H6Q3 29 3 26V22" stroke="currentColor" stroke-width="3.8" stroke-linecap="round"/><circle cx="16" cy="16" r="6.2" fill="currentColor"/></svg>K1QC</div>
<span class="vline"></span><div class="mapLabel"><strong id="program" class="trunc"></strong><small>플로우맵</small></div>
<div class="metrics"><span>화면<b id="screens"></b></span><span>버튼<b id="buttons"></b></span><span>전환 경로<b id="links"></b></span></div>
<span class="vline desktop"></span><div id="timestamp"></div>
<div class="row"><button class="icon" id="help" data-icon="help" title="조작 방법"></button><button class="icon" id="full" data-icon="expand" title="전체 화면"></button></div>
</header>
<main id="board" aria-label="플로우맵 작업 영역"><div id="world"><svg id="linksLayer" class="wires" aria-hidden="true"></svg></div><div id="empty" hidden>분석된 화면이 없습니다.</div></main>
<button class="icon panel" id="expand" data-icon="menu" title="화면 목록 열기" hidden></button>
<aside id="rail" class="panel">
<div class="sideTop"><button id="up" class="icon" data-icon="left" title="목록으로 돌아가기" hidden></button><span id="panelTitle" class="flex">화면 목록</span><button class="icon" id="collapse" data-icon="panel" title="패널 접기"></button></div>
<div id="alert" hidden></div>
<div id="find"><label class="search"><span class="row" data-icon="search"></span><input id="q" type="search" placeholder="화면 또는 버튼 검색" aria-label="화면 또는 버튼 검색" autocomplete="off"></label>
<div class="tabbar"><button id="all" aria-pressed="true">전체</button><button id="issues" aria-pressed="false" title="갈림길, 종료, 최소화, 최대화, 화면 변화 미확인, 캡처 누락">확인 필요</button></div></div>
<div id="detail" hidden></div><div id="list"></div>
<div id="legend">
<span class="row"><i class="keyDot to"></i>화면 전환</span><span class="row"><i class="keyDot back"></i>팝업 복귀</span>
<span class="row"><i class="keyDot"></i>미시도</span><span class="row"><i class="keyDot check"></i>확인 필요</span>
<span class="row"><i class="keyDot blocked"></i>클릭 제외</span><span class="row"><i class="lineKey"></i>이전 경로</span>
</div></aside>
<div id="toolsWrap"><div class="panel tools">
<button class="icon" id="minus" data-icon="minus" title="축소 (−)"></button><button id="pct" title="100%로 보기">100%</button><button class="icon" id="plus" data-icon="plus" title="확대 (+)"></button>
<span class="vline"></span><button class="icon" id="fit" data-icon="fit" title="전체 보기 (0)"></button>
<button class="icon" id="tidy" data-icon="layout" title="자동 정렬 (R)"></button><span class="vline"></span>
<button class="icon" id="pins" data-icon="pins" aria-pressed="true" title="번호와 연결선 표시 (N)"></button>
<button class="icon" id="focus" data-icon="focus" title="선택한 화면 확대 (F)"></button>
</div></div>
<svg id="overview" class="panel" aria-label="미니맵" viewBox="0 0 150 95"></svg>
<div id="tip" role="tooltip" hidden></div>
<section id="guide" class="panel" hidden><strong>플로우맵 사용법</strong><br>
<kbd>휠 · 두 손가락</kbd> 가리킨 위치에서 확대·축소<br><kbd>빈 공간 드래그</kbd> 지도 이동<br>
<kbd>제목 드래그</kbd> 화면 배치 변경<br><kbd>번호 선택</kbd> 인식한 영역과 이동 결과 확인<br>
<kbd>화살표 선택</kbd> 출발 버튼과 도착 화면 확인<br><kbd>화면 두 번 클릭</kbd> 해당 화면 확대<br>
<kbd>0</kbd> 전체 보기　<kbd>R</kbd> 자동 정렬　<kbd>Esc</kbd> 선택 해제</section>
)k1MAP";
    html += R"k1MAP(<script type="application/json" id="map-data">)k1MAP";
    // Localized program and button names can contain markup, including script end tags.
    for (const char c : data) {
        if (c=='<') html += "\\u003c";
        else html += c;
    }
    html += R"k1MAP(</script>
<script>
'use strict';
(()=>{


const $=id=>document.getElementById(id),data=JSON.parse($('map-data').textContent);
const board=$('board'),world=$('world'),layer=$('linksLayer'),rail=$('rail'),list=$('list'),tip=$('tip'),mini=$('overview');
const glyphs={
  help:'M21 12a9 9 0 1 1-18 0 9 9 0 0 1 18 0M9.5 9a2.5 2.5 0 1 1 3.8 2.2c-1.1.6-1.3 1.2-1.3 2M12 16.6v.2',
  expand:'M3 9V4h5m8 0h5v5m0 6v5h-5M8 20H3v-5',
  menu:'M4 6h16M4 12h16M4 18h16',
  panel:'M4 4H20V20H4ZM10 4v16M7 9v6',
  search:'M17 10.5a6.5 6.5 0 1 1-13 0 6.5 6.5 0 0 1 13 0M16 16l5 5',
  left:'M19 12H5m6-6-6 6 6 6',
  right:'M5 12h14m-6-6 6 6-6 6',
  plus:'M5 12H19M12 5v14',minus:'M5 12h14',
  fit:'M3 9V4h5m8 0h5v5m0 6v5h-5M8 20H3v-5M7 8h10v8H7z',
  layout:'M3 4h7v6H3ZM14 4h7v6h-7ZM3 14h7v6H3ZM14 14h7v6h-7Z',
  pins:'M4 8h16M4 16h16M10 3 7 21M17 3l-3 18',
  focus:'M20 12a8 8 0 1 1-16 0 8 8 0 0 1 16 0M12 1v5M12 18v5M1 12h5M18 12h5M12 11v2',
  win:'M3 4h18v16H3ZM3 9h18M6 6.5h.5',
  pop:'M6 16H3V4h14v3M8 9h13v11H8z'
};
function el(parent,tag,cls,txt){
  const e=document.createElement(tag);if(cls)e.className=cls;if(txt!=null)e.textContent=txt;if(parent)parent.appendChild(e);return e;
}
function svg(parent,tag,attrs={}){
  const e=document.createElementNS('http://www.w3.org/2000/svg',tag);
  for(const k in attrs)e.setAttribute(k,attrs[k]);parent.appendChild(e);return e;
}
function icon(parent,name){
  svg(svg(parent,'svg',{class:'ico',viewBox:'0 0 24 24','aria-hidden':'true'}),'path',{d:glyphs[name]});
}
document.querySelectorAll('[data-icon]').forEach(e=>{icon(e,e.dataset.icon);if(e.title)e.setAttribute('aria-label',e.title)});
function btn(p,cls,txt,click){const b=el(p,'button',cls,txt);b.onclick=click;return b}
const clamp=(n,a,b)=>Math.min(b,Math.max(a,n)),fmt=n=>n.toLocaleString('ko-KR'),small=()=>innerWidth<=790;
const bar=50,items=data.nodes,byId=new Map(items.map(n=>[n.id,n])),edges=[];
const offset=(e,x,y)=>{e.style.left=x+'px';e.style.top=y+'px'};
const dateText=String(data.updated).replace(/^(.{10})_(\d\d)-(\d\d)-(\d\d).*$/,'$1 $2:$3');
let selected=null,pick=null,review=false,query='',scale=1,tx=0,ty=0,layoutBounds,zoomFrame=0,hot=null,drag=null,fitMode=true,suppress=false;
$('program').textContent=data.program;document.title=data.program+' · K1QC 플로우맵';
$('timestamp').textContent=fmt(data.runs)+'회 실행  ·  '+dateText;
if(data.skipped){$('alert').hidden=false;$('alert').textContent='불러오지 못한 기록 '+fmt(data.skipped)+'건'}
for(const n of items){
  n.label=n.label||'이름 없는 화면';n.out=[];n.in=[];n.bad=false;
  const ratio=Math.min(490/n.width,470/n.height);
  n.w=Math.max(1,Math.round(n.width*ratio));n.h=Math.max(1,Math.round(n.height*ratio));
  n.pad=Math.max(0,Math.round((255-n.w)/2));n.W=n.w+2*n.pad;n.H=bar+n.h;
  n.actions.forEach((a,i)=>{a.num=i+1;a.routes=[];a.n=n;a.label=a.label||'이름 없는 버튼'});
}
for(const e of data.edges){
  const s=byId.get(e.src),d=byId.get(e.dst),a=s&&s.actions[e.button-1];
  if(!a||!d||s===d||e.total<1)continue;
  Object.assign(e,{s,d,a,back:s.popup&&(!d.popup||a.outcome==='popup_closed')});
  edges.push(e);a.routes.push(e);s.out.push(e);d.in.push(e);
}
$('screens').textContent=fmt(items.length);$('buttons').textContent=fmt(items.reduce((t,n)=>t+n.actions.length,0));
$('links').textContent=fmt(edges.length);$('empty').hidden=!!items.length;
function classify(a){
  if(a.outcome==='app_closed')return ['blocked','앱 종료 · 클릭 제외'];
  if(a.minimize||a.outcome==='app_minimized')return ['blocked','최소화 · 클릭 제외'];
  if(a.outcome==='program_blocked')return ['blocked','사용자 지정 · 모든 화면에서 누름 금지'];
  if(a.outcome==='user_blocked')return ['blocked','사용자 지정 · 누름 금지'];
  if(a.maximize||a.outcome==='app_maximized')return ['blocked','최대화 · 클릭 제외'];
  if(a.risk==='block')return ['blocked','클릭 제외'];
  if(a.routes.length>1)return ['check','도착 화면 '+a.routes.length+'개'];
  if(a.routes.length){
    const r=a.routes[0];
    return r.disabled?['check','이전 전환 기록']:r.back?['back','팝업 복귀']:['to','화면 전환'];
  }
  if(a.outcome==='popup_closed')return ['back','팝업 닫힘'];
  if(a.disabled||a.total>0)return ['check','전환 미확인'];
  if(a.risk==='confirm')return ['check','확인 필요'];
  return ['','미시도'];
}
const details=a=>a.kind==='back'?'뒤로':(a.kind==='swipe'?'드래그 ':'클릭 ')+'('+a.x+', '+a.y+')'+(a.kind==='swipe'?' → ('+a.x2+', '+a.y2+')':'');
const desc=a=>'#'+a.num+'  '+a.label+'   ·   '+a.state+'\n'+details(a)+'   ·   '+fmt(a.total||0)+'회'+a.routes.map(e=>'\n→  '+e.d.id+'  '+e.d.label+'   '+fmt(e.total)+'회'+(e.disabled?' · 이전 경로':'')).join('');
function checkNode(n){
  const issues=[];
  if(!n.capture||n.bad)issues.push('캡처 없음');
  if(!n.ready)issues.push('분석 대기');
  const blocked=n.actions.filter(a=>a.cls==='blocked').length,conflict=n.actions.filter(a=>a.routes.length>1).length;
  const extra=n.actions.filter(a=>a.cls==='check'&&a.routes.length<=1).length;
  if(blocked)issues.push('클릭 제외 '+blocked);
  if(conflict)issues.push('복수 경로 '+conflict);
  if(extra)issues.push('전환 확인 필요 '+extra);
  n.issue=issues.join(' · ');n.danger=blocked>0||n.bad||!n.capture;
}
for(const n of items){for(const a of n.actions)[a.cls,a.state]=classify(a);checkNode(n)}
function moveTip(e){
  offset(tip,clamp(e.clientX+17,6,innerWidth-tip.offsetWidth-8),clamp(e.clientY+17,6,innerHeight-tip.offsetHeight-8));
}
function hint(e,text,a){
  if(drag||e.pointerType==='touch')return;
  tip.textContent=text;tip.hidden=false;moveTip(e);hot=a;highlight();
}
function hideTip(){if(!tip.hidden||hot){tip.hidden=true;hot=null;highlight()}}
function bindHint(elem,txt,a){
  elem.onpointerenter=ev=>hint(ev,txt,a);
  elem.onpointermove=moveTip;elem.onpointerleave=hideTip;
}
function placeMarks(n){
  const used=[],w=n.w,h=n.h,r=15;
  const clampx=v=>clamp(v,r,Math.max(r,w-r)),clampy=v=>clamp(v,r,Math.max(r,h-r));
  for(const a of n.actions){
    const px=a.kind==='back'?24:w*a.x/n.width,py=a.kind==='back'?h-23:h*a.y/n.height;
    let x=clampx(px),y=clampy(py);
    const free=(x,y)=>used.every(p=>(p.x-x)**2+(p.y-y)**2>=31**2);
    if(!free(x,y)&&used.length<128){
      outer:for(let d=32;d<Math.max(w,h)*1.5;d+=16){
        const steps=Math.ceil(d/3.6);
        for(let k=0;k<steps;k++){
          const t=k*Math.PI*2/steps,u=clampx(px+d*Math.cos(t)),v=clampy(py+d*Math.sin(t));
          if(free(u,v)){x=u;y=v;break outer}
        }
      }
    }
    used.push({x,y});a.px=x+n.pad;a.py=y+bar;
    const fx=px+n.pad;
    if(Math.hypot(x-px,y-py)>13){
      const d='M'+fx+' '+py+'L'+a.px+' '+y;
      svg(n.guides,'path',{class:'stem',d});svg(n.guides,'path',{class:'core',d});
      svg(n.guides,'circle',{class:'dot',cx:fx,cy:py,r:3.8});
    }
    const b=btn(n.shot,'num '+a.cls,String(a.num),()=>select(n,a));a.pin=b;
    offset(b,a.px,y);b.setAttribute('aria-label',n.id+' '+desc(a));
    bindHint(b,desc(a),a);
  }
}
const watcher='IntersectionObserver' in window?new IntersectionObserver(entries=>{
  for(const it of entries){if(it.isIntersecting){it.target.src=it.target.dataset.path;watcher.unobserve(it.target)}}
},{root:board,rootMargin:'600px'}):null;
for(const n of items){
  const card=n.el=el(world,'section','card'+(n.popup?' dialog':''));card.dataset.id=n.id;
  card.style.width=n.W+'px';
  const head=el(card,'div','bar row');el(head,'span','sid',n.id);
  el(head,'span','flex trunc',n.label);el(head,'span','badge',n.popup?'팝업':n.actions.length+'개');
)k1MAP";
    html += R"k1MAP(  head.title=n.label+' · '+n.width+' × '+n.height+' px';
  const shot=n.shot=el(card,'div','shot');shot.style.height=n.h+'px';
  const fallback=()=>{const m=el(shot,'div','missing');el(m,'span',null,n.ready?'캡처 없음':'분석 대기');shot.prepend(m)};
  if(n.capture){
    const im=el(shot,'img');im.draggable=false;im.alt=n.label;im.decoding='async';
    im.style.left=n.pad+'px';im.style.width=n.w+'px';
    im.onerror=()=>{im.remove();n.bad=true;fallback();checkNode(n);if(!selected)showList();else if(selected===n)showDetail(n)};
    im.dataset.path=n.capture;if(watcher)watcher.observe(im);else im.src=n.capture;
  }else fallback();
  n.guides=svg(shot,'svg',{class:'local',width:n.W,height:n.h});
  n.wires=svg(shot,'svg',{class:'local',width:n.W,height:n.h});
  n.box=el(shot,'div','outline');n.box.hidden=true;
  placeMarks(n);
  card.onclick=e=>{if(!e.target.closest('button,.path'))select(n,null)};
  card.ondblclick=e=>{if(!e.target.closest('button,.path')){select(n,null);zoomNode(n)}};
}
// Breadth-first columns keep forward navigation near its source. Fold long chains into bands.
function arrange(){
  const seen=new Set(),levels=[];
  function walk(start){
    let wave=[start];seen.add(start);
    while(wave.length){
      levels.push(wave);const next=[];
      for(const n of wave)for(const e of n.out)if(!seen.has(e.d)){seen.add(e.d);next.push(e.d)}
      wave=next;
    }
  }
  const starts=items.filter(n=>n.out.length&&!n.in.length);
  for(const n of [...starts,...items])if(!seen.has(n)&&n.out.length)walk(n);
  const solo=items.filter(n=>!seen.has(n)),cap=Math.max(2,Math.ceil(Math.sqrt(items.length*1.12)));
  if(solo.length)levels.push(solo);
  const cols=[];
  for(const v of levels)for(let j=0;j<v.length;j+=cap)cols.push(v.slice(j,j+cap));
  const colCount=Math.min(cols.length,Math.max(3,Math.ceil(Math.sqrt(items.length*1.42))));
  const gapX=166,gapY=106,stepX=490+gapX;
  let y=0,dir=1;
  for(let i=0;i<cols.length;i+=colCount){
    const row=cols.slice(i,i+colCount),heights=row.map(c=>c.reduce((acc,n)=>acc+n.H+gapY,0)-gapY),maxH=Math.max(...heights);
    row.forEach((col,j)=>{
      let top=y+(maxH-heights[j])/2;
      for(const n of col){
        n.x=(dir>0?j:colCount-1-j)*stepX+(490-n.W)/2;n.y=top;
        offset(n.el,n.x,n.y);top+=n.H+gapY;
      }
    });
    y+=maxH+gapY+38;dir=-dir;
  }
  measure();route();
}
function measure(){
  let x=Infinity,y=Infinity,r=-Infinity,b=-Infinity;
  for(const n of items){x=Math.min(x,n.x);y=Math.min(y,n.y);r=Math.max(r,n.x+n.W);b=Math.max(b,n.y+n.H)}
  if(!items.length){x=y=0;r=b=1}
  layoutBounds={x,y,r,b,w:r-x,h:b-y};
}


// The first curve sits on its own screenshot. Inter-screen paths are behind the other cards.
function wire(parent,e,outer){
  const g=svg(parent,'g',{class:'path '+(e.disabled?'old':e.back?'return':'')});
  const halo=svg(g,'path',{class:'halo'}),line=svg(g,'path',{class:'line'});
  const arrow=outer?svg(g,'path',{class:'arrow'}):null;
  const hit=svg(g,'path',{class:'hit'});
  const text=e.src+'   #'+e.button+' '+e.a.label+'\n→ '+e.dst+'  '+e.d.label+'  ·  '+fmt(e.total)+'회'+(e.disabled?' · 이전 경로':'');
  bindHint(hit,text,e.a);
  hit.onclick=ev=>{ev.stopPropagation();select(e.s,e.a);frame([e.s,e.d],1.6)};
  return {g,set(d){for(const path of [halo,line,hit])path.setAttribute('d',d)},arrow};
}
for(const e of edges){e.outer=wire(layer,e,true);e.inner=wire(e.s.wires,e,false)}
function route(){
  for(const n of items)n.ports={left:[],right:[]};
  for(const e of edges){
    const {s,d,a}=e,dx=d.x+d.W/2-s.x-s.W/2;
    e.vertical=Math.abs(dx)<(s.W+d.W)/2+32;
    e.dir=e.vertical?(a.px>=s.W/2?1:-1):(dx>0?1:-1);
    e.exit=e.vertical?e.dir:-e.dir;
    d.ports[e.exit===1?'right':'left'].push(e);
  }
  for(const n of items)for(const ports of Object.values(n.ports)){
    ports.sort((a,b)=>(a.s.y+a.a.py)-(b.s.y+b.a.py));
    ports.forEach((e,i)=>e.endY=n.y+bar+n.h*.5+(i-(ports.length-1)/2)*Math.min(44,(n.h-28)/Math.max(1,ports.length)));
  }
  let i=0;
  for(const e of edges){
    const {s,d,a,dir,exit}=e;
    const localX=dir>0?s.W:0;
    const sx=s.x+localX,ex=d.x+(exit>0?d.W:0)+exit*7,ey=e.endY;
    const y=a.py-bar,x=a.px;
    const sy=s.y+bar+clamp(y+(a.routes.indexOf(e)-(a.routes.length-1)/2)*25+((ey>s.y+a.py)?1:-1)*Math.min(20,Math.abs(x-localX)*.14),10,s.h-10);
    const tail=sy-s.y-bar,mid=(x+localX)/2;
    e.inner.set('M'+x+' '+y+' C'+mid+' '+y+' '+mid+' '+tail+' '+(localX+dir*1)+' '+tail);
    let path='M'+sx+' '+sy, bend=Math.min(140,Math.max(55,Math.abs(ex-sx)*.53));
    const start=sx+dir*bend,end=ex+exit*bend;
    if(e.vertical){
      const side=(dir>0?Math.max(sx,ex):Math.min(sx,ex))+dir*(58+(i%4)*13);
      path+=' C'+side+' '+sy+' '+side+' '+ey+' '+ex+' '+ey;
    } else if(Math.abs(ex-sx)>590){
      const north=sy+ey<layoutBounds.y+layoutBounds.b;
      const lane=north?layoutBounds.y-40-(i%4)*14:layoutBounds.b+40+(i%4)*14;
      const r=north?36:-36;
      const p=sx+dir*55,q=ex+exit*55;
      path+=' Q'+p+' '+sy+' '+p+' '+(sy-r)+' L'+p+' '+(lane+r)+' Q'+p+' '+lane+' '+(p+dir*40)+' '+lane+' L'+(q+exit*40)+' '+lane+' Q'+q+' '+lane+' '+q+' '+(lane+r)+' L'+q+' '+(ey-r)+' Q'+q+' '+ey+' '+ex+' '+ey;
    }else path+=' C'+start+' '+sy+' '+end+' '+ey+' '+ex+' '+ey;
    e.outer.set(path);
    e.outer.arrow.setAttribute('d','M'+ex+' '+ey+'l'+(exit*16)+' -8v16Z');
    ++i;
  }
}
function highlight(){
  const a=hot||pick,cur=a?a.n:selected;
  const near=new Set();
  for(const e of edges){
    const on=a?e.a===a:cur&&(e.s===cur||e.d===cur);
    if(on){near.add(e.s);near.add(e.d)}
    for(const piece of [e.inner,e.outer]){
      piece.g.classList.toggle('muted',!!cur&&!on);piece.g.classList.toggle('hot',!!on);
      if(on&&!hot&&piece.g.parentNode.lastChild!==piece.g)piece.g.parentNode.appendChild(piece.g);
    }
  }
  for(const n of items){
    n.el.classList.toggle('active',cur===n);n.el.classList.toggle('related',n!==cur&&near.has(n));
    n.el.classList.toggle('fade',cur?n!==cur&&!near.has(n):!visible(n));n.box.hidden=true;
    for(const b of n.actions){b.pin.classList.toggle('on',pick===b);b.pin.classList.toggle('hover',hot===b)}
  }
  if(!a)return;
  const n=a.n,box=n.box;
  if(a.right>a.left&&a.bottom>a.top){
    offset(box,n.pad+n.w*a.left/n.width,n.h*a.top/n.height);
    box.style.width=(a.right-a.left)*n.w/n.width+'px';box.style.height=(a.bottom-a.top)*n.h/n.height+'px';box.hidden=false;
  }
}
function matches(n){return !query||[n.id,n.label,...n.actions.map(a=>a.label)].join(' ').toLowerCase().includes(query)}
function visible(n){return (!review||n.issue)&&matches(n)}
function showList(){
  $('find').hidden=false;$('detail').hidden=true;$('up').hidden=true;
  $('panelTitle').textContent='화면 목록';$('legend').hidden=false;
  $('all').textContent='전체 '+items.length;$('issues').textContent='확인 필요 '+items.filter(n=>n.issue).length;
  $('all').setAttribute('aria-pressed',String(!review));$('issues').setAttribute('aria-pressed',String(review));
  list.replaceChildren();
  for(const n of items.filter(visible)){
    const b=btn(list,'item'+(n.popup?' dialog':''),'',()=>{select(n,null);zoomNode(n)});
    b.title=n.label+(n.issue?' · '+n.issue:'');b.dataset.id=n.id;
    el(b,'span','sid',n.id);el(b,'span','trunc flex',n.label);
    if(n.issue)el(b,'span','alert'+(n.danger?' bad':''));
    icon(b,n.popup?'pop':'win');
    b.onmouseenter=()=>n.el.classList.add('related');b.onmouseleave=()=>n.el.classList.remove('related');
  }
)k1MAP";
    html += R"k1MAP(  if(!list.children.length)el(list,'div','mini','해당하는 화면이 없습니다.').style.padding='15px';
}
function showDetail(n){
  $('panelTitle').textContent=n.id+(n.popup?'  ·  팝업':'  ·  화면');
  $('find').hidden=$('legend').hidden=true;$('detail').hidden=$('up').hidden=false;
  const p=$('detail');p.replaceChildren();list.replaceChildren();
  el(p,'h2','',n.label);
  el(p,'div','mini',n.width+' × '+n.height+' px  ·  버튼 '+n.actions.length+'개  ·  전환 '+n.out.length+'개');
  if(n.issue)el(p,'div','note',n.issue);
  const links=el(p,'div','row');
  btn(links,'','화면 맞춤',()=>zoomNode(n));
  if(n.capture&&!n.bad&&!data.tablet&&!n.capture.startsWith("data:")){const link=el(links,'a','','원본 보기');link.href=n.capture;link.target='_blank';link.rel='noopener'}
  if(n.report&&!data.tablet){const link=el(links,'a','','실행 보고서');link.href=n.report;link.target='_blank';link.rel='noopener'}
  let activeRow;
  for(const a of n.actions){
    const row=el(list,'div','action'+(a===pick?' sel':''));
    const b=btn(row,'','',()=>{select(n,a===pick?null:a);if(pick)zoomNode(n)});
    el(b,'span','keyDot '+a.cls,String(a.num));
    const caption=el(b,'span','flex');el(caption,'div','',a.label);
    el(caption,'div','mini',a.state+' · '+fmt(a.total)+'회');
    b.onpointerenter=ev=>{if(ev.pointerType!=='touch'){hot=a;highlight()}};
    b.onpointerleave=()=>{hot=null;highlight()};
    if(a===pick){
      activeRow=row;el(row,'div','expected',details(a)+(a.expected?'  ·  예상 '+a.expected:''));
    }
    for(const e of a.routes){
      const j=btn(row,'jump','',()=>{select(e.d,null);zoomNode(e.d)});
      icon(j,'right');el(j,'span','trunc flex',e.dst+' '+e.d.label);el(j,'span','',fmt(e.total)+'회');
      j.title='도착 화면으로 이동'+(e.disabled?' · 이전 경로':'');
    }
  }
  if(!n.actions.length)el(list,'div','mini',n.ready?'인식한 버튼 없음':'버튼 분석 대기 중').style.padding='14px';
  if(activeRow)list.scrollTop=activeRow.offsetTop-list.offsetTop-20;else list.scrollTop=0;
}
function select(n,a){
  hot=null;tip.hidden=true;selected=n;pick=a;
  if(n){fold(false);showDetail(n)}else showList();
  highlight();renderMini();view();
}
function fold(yes){rail.hidden=yes;$('expand').hidden=!yes;document.body.classList.toggle('fold',yes)}
function viewport(){
  const left=rail.hidden||small()?0:rail.offsetLeft+rail.offsetWidth+10;
  const w=board.clientWidth-left,h=board.clientHeight-66;
  return {left,w,h,cx:left+w/2,cy:h/2};
}
function frame(group,limit=1.22){
  if(!group.length)return;
  if(small())fold(true);
  const box=viewport();
  let x=Infinity,y=Infinity,r=-Infinity,b=-Infinity;
  for(const n of group){x=Math.min(x,n.x);y=Math.min(y,n.y);r=Math.max(r,n.x+n.W);b=Math.max(b,n.y+n.H)}
  const pad=group.length>1?(group===items&&edges.some(e=>Math.abs(e.d.x-e.s.x)>1150)?186:116):42;
  scale=clamp(Math.min((box.w-22)/(r-x+pad),(box.h-26)/(b-y+pad)),.005,limit);
  tx=box.cx-(r+x)*scale/2;ty=box.cy-(b+y)*scale/2;fitMode=group===items;view();
}
function zoomNode(n){frame([n],2.5)}
function zoom(factor,x,y){
  const box=viewport();if(x==null)x=box.cx;if(y==null)y=box.cy;
  const next=clamp(scale*factor,.005,7);
  tx=x-(x-tx)*next/scale;ty=y-(y-ty)*next/scale;scale=next;fitMode=false;view();
}
function renderMini(){
  if(!items.length)return;
  const b=layoutBounds,s=Math.min(140/b.w,85/b.h);
  const sx=(150-b.w*s)/2-b.x*s,sy=(95-b.h*s)/2-b.y*s;
  mini.replaceChildren();mini.coords={s,sx,sy};
  for(const e of edges)svg(mini,'line',{x1:sx+(e.s.x+e.s.W/2)*s,y1:sy+(e.s.y+e.s.H/2)*s,x2:sx+(e.d.x+e.d.W/2)*s,y2:sy+(e.d.y+e.d.H/2)*s,stroke:'#b4c6d7','stroke-width':1});
  for(const n of items)svg(mini,'rect',{x:sx+n.x*s,y:sy+n.y*s,width:n.W*s,height:n.H*s,rx:1.4,fill:selected===n?'#0b9788':n.popup?'#938acb':'#8097b0'});
  mini.view=svg(mini,'rect',{fill:'#0eaa8c12',stroke:'#008374','stroke-width':1.6,rx:2});
}
function view(){
  if(zoomFrame)return;
  zoomFrame=requestAnimationFrame(()=>{
    zoomFrame=0;world.style.transform='translate('+tx+'px,'+ty+'px) scale('+scale+')';
    let spacing=25*scale;while(spacing<15)spacing*=2;while(spacing>32)spacing/=2;
    board.style.backgroundSize=spacing+'px '+spacing+'px';board.style.backgroundPosition=tx+'px '+ty+'px';
    $('pct').textContent=(scale<.1?(scale*100).toFixed(1):Math.round(scale*100))+'%';
    if(mini.view&&mini.coords){
      const {s,sx,sy}=mini.coords,box=viewport();
      const x=(box.left-tx)/scale*s+sx,y=-ty/scale*s+sy;
      const x1=clamp(x,1,148),y1=clamp(y,1,93);
      mini.view.setAttribute('x',x1);mini.view.setAttribute('y',y1);
      mini.view.setAttribute('width',Math.max(1,Math.min(149,x+box.w/scale*s)-x1));
      mini.view.setAttribute('height',Math.max(1,Math.min(94,y+box.h/scale*s)-y1));
    }
  });
}
function miniMove(e){
  const box=viewport(),r=mini.getBoundingClientRect(),{s,sx,sy}=mini.coords;
  tx=box.cx-(150*(e.clientX-r.left-5)/(r.width-10)-sx)*scale/s;ty=box.cy-(95*(e.clientY-r.top-5)/(r.height-10)-sy)*scale/s;
  fitMode=false;view();
}
mini.onpointerdown=e=>{if(mini.coords){mini.setPointerCapture(e.pointerId);miniMove(e)}};
mini.onpointermove=e=>{if(mini.hasPointerCapture(e.pointerId))miniMove(e)};


const pts=new Map();
function pointer(e){return {x:e.clientX,y:e.clientY-board.getBoundingClientRect().top}}
function pair(){
  const [a,b]=[...pts.values()];return {x:(a.x+b.x)/2,y:(a.y+b.y)/2,d:Math.max(1,Math.hypot(a.x-b.x,a.y-b.y))};
}
board.addEventListener('wheel',e=>{
  e.preventDefault();hideTip();
  const {x,y}=pointer(e);
  zoom(Math.exp(-clamp(e.deltaY*(e.deltaMode===1?19:1),-220,220)*.0019),x,y);
},{passive:false});
board.onpointerdown=e=>{
  if(e.button>1)return;
  suppress=false;const p=pointer(e);pts.set(e.pointerId,p);
  if(pts.size===2){drag={pair:pair(),moved:true};suppress=true;board.setPointerCapture(e.pointerId);return}
  if(pts.size>2)return;
  const h=e.target.closest('.bar'),n=h&&byId.get(h.parentNode.dataset.id);
  drag={id:e.pointerId,start:p,x:n?n.x:tx,y:n?n.y:ty,n,src:e.target};
  if(e.pointerType==='mouse'&&e.button===1)e.preventDefault();
};
board.onpointermove=e=>{
  if(!drag||!pts.has(e.pointerId))return;
  const p=pointer(e);pts.set(e.pointerId,p);
  if(pts.size>=2&&drag.pair){
    const a=drag.pair,b=pair();zoom(b.d/a.d,a.x,a.y);tx+=b.x-a.x;ty+=b.y-a.y;drag.pair=b;hideTip();return;
  }
  if(e.pointerId!==drag.id)return;
  const dx=p.x-drag.start.x,dy=p.y-drag.start.y;
  if(!drag.moved&&Math.hypot(dx,dy)<4)return;
  if(!drag.moved){board.setPointerCapture(e.pointerId);board.classList.add('drag');hideTip()}
  fitMode=false;drag.moved=true;suppress=true;
  const n=drag.n;
  if(n){n.x=drag.x+dx/scale;n.y=drag.y+dy/scale;offset(n.el,n.x,n.y);measure();route()}
  else{tx=drag.x+dx;ty=drag.y+dy}
  view();
};
function finishDrag(e){
  if(!pts.has(e.pointerId))return;
  pts.delete(e.pointerId);
  if(drag&&drag.n&&drag.moved)renderMini();
  if(pts.size===1&&drag&&drag.pair){
    const [id,p]=pts.entries().next().value;drag={id,start:p,x:tx,y:ty,moved:true};return;
  }
  if(!pts.size){drag=null;board.classList.remove('drag')}
}
window.addEventListener('pointerup',finishDrag);window.addEventListener('pointercancel',finishDrag);
board.addEventListener('click',e=>{
  if(suppress){e.preventDefault();e.stopImmediatePropagation();suppress=false;return}
  if(!e.target.closest('.card,.path')){select(null,null);$('guide').hidden=true;if(small())fold(true)}
},true);
function filter(){
)k1MAP";
    html += R"k1MAP(  query=$('q').value.trim().toLowerCase();showList();highlight();
}
$('q').oninput=filter;$('q').onkeydown=e=>{if(e.key==='Enter'){const n=items.find(visible);if(n){select(n,null);zoomNode(n)}}};
$('all').onclick=()=>{review=false;filter()};$('issues').onclick=()=>{review=true;filter()};
$('up').onclick=()=>select(null,null);$('expand').onclick=()=>{fold(false);if(fitMode&&!small())frame(items)};
$('collapse').onclick=()=>{fold(true);if(fitMode)frame(items)};
$('plus').onclick=()=>zoom(1.25);$('minus').onclick=()=>zoom(.8);$('pct').onclick=()=>zoom(1/scale);
$('fit').onclick=()=>{select(null,null);frame(items)};
$('focus').onclick=()=>{const n=selected||items.find(visible)||items[0];if(n){select(n,pick);zoomNode(n)}};
$('pins').onclick=()=>{$('pins').setAttribute('aria-pressed',String(!board.classList.toggle('clean')))};
$('tidy').onclick=()=>{arrange();renderMini();$('fit').click()};
$('help').onclick=()=>{$('guide').hidden=!$('guide').hidden};
$('full').hidden=!document.fullscreenEnabled;$('full').onclick=()=>{if(document.fullscreenElement)document.exitFullscreen();else document.documentElement.requestFullscreen()};
window.addEventListener('keydown',e=>{
  if(e.key==='Escape'){$('guide').hidden=true;$('q').blur();select(null,null);return}
  if(e.target===$('q')||e.ctrlKey||e.altKey||e.metaKey)return;
  const key={'0':'fit','-':'minus','+':'plus','=':'plus','1':'pct',r:'tidy',n:'pins',f:'focus'}[e.key.toLowerCase()];
  if(key){$(key).click();e.preventDefault()}
});
window.addEventListener('resize',()=>{if(fitMode)frame(items);else view()});
fold(small());arrange();showList();renderMini();frame(items);
})();
</script>
</body></html>
)k1MAP";
    return html;
}
// END K1QC MAP

struct Session {
    const Config& cfg;
    const Hooks& hooks;
    Status st;
    Clock::time_point start, lastPublish;
    Clock::duration pausedTime{};
    std::optional<Clock::time_point> pausedAt;
    std::optional<Node> preview;
    struct HistoryFrame {
        Surface surface, owner;
        Bytes fp, pixels;
        bool png = false, stable = false;
        long long clientId = 0;
    };
    std::deque<HistoryFrame> history;
    std::optional<HistoryFrame> frozen;
    std::vector<int> pages; // -1 for frozen, otherwise an index into history.
    int position = 0;
    Surface root, active;
    int restored = 0, duration = 0;
    bool automatic = true, dirty = false, cancelled = false;
    double savedSpeed = 1;
    std::string started;
    Json identity;
    fs::path programDir, cacheFile;
    // A click can discover a new screen before its source action is updated.
    // Appending at the back must preserve all existing node and action references.
    std::deque<Node> nodes;
    std::vector<ScreenOutcomes> outcomes;
    ProgramBlocks blocks;
    // The profile only contains geometry and blank screen identifiers.
    // A delivery ticket and its current HWND never survive this run.
    struct Binding {
        ScreenBlock screen;
        Surface owner;
        long long clientId;
        Bytes tile;
        std::shared_ptr<KeyboardText> text;
        bool queued=false;
    };
    std::vector<Binding> bindings;
    // Rule identity is independent of the current focus colour and dispatch
    // ticket. Answers and blank crops belong to the selected target, in RAM.
    struct FieldAnswer {
        ScreenBlock rule;
        Surface owner;
        long long client;
        std::shared_ptr<const Bytes> blank;
        std::shared_ptr<KeyboardText> value;
    };
    std::vector<FieldAnswer> localAnswers;
    std::vector<FieldAnswer>& answers;
    // Once a field is filled, only the pre-input frame can be displayed or
    // archived until the operator leaves this form. Editing/removing a binding
    // while paused must not reset the guard for any of the other fields.
    std::vector<ProgramBlock> filled;
    std::optional<HistoryFrame> beforeText;
    // A durable arrow is a template. This permission is for one visit only.
    struct NextClick {
        ScreenBlock screen;
        Surface owner;
        long long clientId;
        Bytes tile;
    };
    std::optional<NextClick> nextClick;
    bool nextAttempted=false;
    // A completed group stays consumed on the current screen. Protect its
    // fields even while exploring other controls or displaying an owned popup.
    struct FieldMark {
        Bytes colours,strokes;
    };
    struct InputVisit {
        HistoryFrame page; // geometry + fingerprint only
        std::vector<ProgramBlock> fields;
        std::vector<std::shared_ptr<const Bytes>> blanks;
        std::vector<FieldMark> marks; // private reference tiles, never serialized
        ProgramBlock button{};
        bool shown=false,away=false;
    };
    std::vector<InputVisit> visits;
    std::optional<Bytes> pendingTap;
    bool replanAfterText=false;
    bool formEdited=false;
    bool outcomesDirty = false;
    std::optional<std::pair<int,Action>> delivered;
    Image deliveredFrame;
    std::ofstream log;
    std::deque<Json> recent;
    std::vector<int> times;
    struct Goal {
        Scenario info;
        int source;
        Candidate* action; // In the immutable replay graph. Paused edits only change exclusions.
        int starts=0, matches=0, failures=0;
    };
    std::vector<Goal> goals;
    std::set<const Candidate*> selected;
    std::minstd_rand randomizer;
    int activeGoal=-1, lastGoal=-1;
    std::string lastMethod;
    long long lastSurface=0;
    bool uniformSaved=false;
    bool replanningQA=false;

    Json captureTrace() const {
        const auto& d=*hooks.diagnostics;
        Json result={{"title",clean(cfg.windowTitle,260)},{"hostPid",std::to_string(d.hostPid)},
                     {"hostHwnd",std::to_string(d.hostHwnd)},{"targetPid",std::to_string(d.targetPid)},
                     {"targetHwnd",std::to_string(d.targetHwnd)},{"width",d.width},{"height",d.height},
                     {"method",d.method},{"virtualMouse",d.virtualMouse}};
        if (d.surface) result["surfaceHwnd"]=std::to_string(d.surface);
        if (d.lastInput) result["lastInputHwnd"]=std::to_string(d.lastInput);
        if (uniformSaved) result["uniformFile"]="capture_uniform.png";
        return result;
    }

    void saveUniform() {
        if (!hooks.diagnostics || hooks.diagnostics->uniform.rgb.empty()) return;
        auto im=std::exchange(hooks.diagnostics->uniform,Image{});
        if (!hooks.encodePng) return;
        if (cfg.sizeScoped && (im.popup ? im.rootWidth!=root.width || im.rootHeight!=root.height :
            im.width!=root.width || im.height!=root.height)) return;
        try {
            require(im.width>0 && im.height>0 && im.width<=16384 && im.height<=16384 &&
                    im.rgb.size()==std::size_t(im.width)*im.height*3);
            // Never save an unmasked row, even if an adapter was built separately.
            const auto offset=std::size_t(im.height*cfg.mask/100)*im.width*3;
            std::fill_n(im.rgb.begin(),offset,0);
            const auto png=hooks.encodePng(im);
            constexpr unsigned char sig[]={137,80,78,71,13,10,26,10};
            require(png.size()>=33 && std::equal(std::begin(sig),std::end(sig),png.begin()));
            writeFile(st.folder/"capture_uniform.png",reinterpret_cast<const char*>(png.data()),png.size());
            uniformSaved=true;
        } catch (...) {
            event("capture_failed",-1,-1,"capture_uniform.png",0,"ERR_ENGINE_UNIFORM_SAVE");
            return;
        }
        event("uniform_frame",-1,-1,"capture_uniform.png",0,"INFO_EVENT_UNIFORM");
    }

    Session(const Config& c, const Hooks& h, std::vector<FieldAnswer>* shared=nullptr)
        : cfg(c), hooks(h), answers(shared ? *shared : localAnswers) {
        duration = std::clamp(c.seconds, 1, 86400);
        st.speed = clampSpeed(c.speed);
        automatic = c.automatic;
    }

    double elapsed() const {
        return std::chrono::duration<double>(pausedAt.value_or(Clock::now())-start-pausedTime).count();
    }

    void publish(bool force = false) {
        if (!force && Clock::now()-lastPublish < 100ms) return;
        st.elapsed = elapsed();
        if (hooks.speed) st.speed = clampSpeed(hooks.speed());
        if (hooks.automatic) automatic = hooks.automatic();
        if (hooks.publish) hooks.publish(st);
        lastPublish = Clock::now();
    }

    void speed(double value) {
        st.speed = clampSpeed(value);
        if (hooks.setSpeed) hooks.setSpeed(st.speed);
    }

    bool stop() {
        if (hooks.cancel && hooks.cancel()) cancelled = true;
        return cancelled || elapsed() >= duration;
    }

    void poll() {
        if (stop()) {
            if (cancelled) throw End{"stopped", "STOP_ENGINE_USER"};
            throw End{"done", "DONE_ENGINE_TIME"};
        }
    }

    bool paused() const { return hooks.paused && hooks.paused(); }

    static constexpr std::size_t historyLimit = 96u * 1024 * 1024;
    void addHistory(HistoryFrame frame) {
        if (frame.pixels.size()+frame.fp.size()>historyLimit) return;
        history.push_front(std::move(frame));
        std::size_t used=0;
        for (const auto& item : history) used+=item.pixels.size()+item.fp.size();
        // Prefer keeping stable screens and short-lived popup clients over
        // intermediate samples of a changing main window.
        while (used>historyLimit || history.size()>HistoryFrames) {
            auto victim=history.end()-1;
            for (auto it=victim;it!=history.begin();--it) {
                if (it->stable) continue;
                if (victim->stable || !it->surface.popup) victim=it;
                if (!it->surface.popup) break;
            }
            used-=victim->pixels.size()+victim->fp.size();
            history.erase(victim);
        }
    }

    // This run only. Never retain unvalidated or unmasked pixels. Reuse report
    // PNGs for stable screens, but keep even a single verified popup sample.
    void rememberFrame(const Image& im, const Bytes& fp, bool stable = false, Bytes png = {}) {
        if (!cfg.systemMouse || !hooks.pauseRequest || !hooks.pauseResult) return;
        const bool encoded = hooks.decodePng && !png.empty() && png.size() < im.rgb.size();
        if ((encoded ? png.size() : im.rgb.size()) + fp.size()>historyLimit) return;
        auto found = std::find_if(history.begin(),history.end(),[&](const HistoryFrame& item) {
            return item.surface==active && matches(item.fp,fp);
        });
        if (found!=history.end()) {
            if (!stable || found->png || (found->stable && !encoded)) {
                if (found!=history.begin()) std::rotate(history.begin(),found,found+1);
                return;
            }
            history.erase(found);
        }
        addHistory({active,root,fp,encoded ? std::move(png) : im.rgb,encoded,stable});
    }

    // The page set is immutable for one pause, including subsequent edits.
    // Do not re-read the target when returning from an already closed dialog.
    void freezePages() {
        if (!pages.empty()) return;
        if (beforeText) {
            // Review only the pre-input frame, including for rule removal.
            frozen=*beforeText;
            pages.push_back(-1);
            return;
        }
        Image im;
        try { if (hooks.pauseCapture) im=hooks.pauseCapture(); }
        catch (const std::exception&) {
            if (history.empty()) throw;
        }
        poll();
        if (!im.rgb.empty() || history.empty()) {
            Session probe(cfg,hooks);
            probe.root=root;
            probe.validateFrame(im);
            require(protectInputs(im,probe.active,false),"ERR_ENGINE_FIELDS_NOT_EMPTY");
            frozen=HistoryFrame{probe.active,probe.root,fingerprint(im),std::move(im.rgb),false,false,im.clientId};
            pages.push_back(-1);
        }
        for (int i=0; i<int(history.size()); ++i) {
            const auto& item=history[i];
            if (frozen && frozen->surface==item.surface && matches(frozen->fp,item.fp)) continue;
            pages.push_back(i);
        }
    }

    const HistoryFrame& page(int i) const {
        return pages[i]<0 ? *frozen : history[pages[i]];
    }

    // Browsing never changes the active client, graph position or queued input.
    PauseResult openPreview(PauseEdit::Op op=PauseEdit::Op::Open) {
        using Op=PauseEdit::Op;
        freezePages();
        PauseResult result;
        result.total=int(pages.size());
        for (int i=0;i<result.total;++i)
            if (page(i).surface.popup) ++result.popupCount;
        int target=position;
        if (op==Op::Older) target=std::min(position+1,result.total-1);
        if (op==Op::Newer) target=std::max(position-1,0);
        if (op==Op::Latest) target=0;
        if (op==Op::Popup && result.popupCount) {
            do { target=(target+1)%result.total; } while (!page(target).surface.popup);
        }
        const auto& item=page(target);
        const auto& surface=item.surface;
        result.position=target;
        result.current=pages[target]<0 && !beforeText;
        result.redraw=pages[target]<0 && beforeText.has_value();
        if (surface.popup)
            result.screenName=beforeText ? "INFO_ENGINE_PREVIEW_BEFORE_POPUP" :
                target ? "INFO_ENGINE_PREVIEW_PREVIOUS_POPUP" : frozen ? "INFO_ENGINE_PREVIEW_CURRENT_POPUP" : "INFO_ENGINE_PREVIEW_RECENT_POPUP";
        else
            result.screenName=beforeText ? "INFO_ENGINE_PREVIEW_BEFORE" :
                target ? "INFO_ENGINE_PREVIEW_PREVIOUS" : frozen ? "INFO_ENGINE_PREVIEW_CURRENT" : "INFO_ENGINE_PREVIEW_RECENT";
        if (item.png) {
            result.frame=hooks.decodePng(item.pixels);
            require(result.frame.width==surface.width && result.frame.height==surface.height,
                    "ERR_ENGINE_PREVIEW_READ");
        } else {
            result.frame.width=surface.width;
            result.frame.height=surface.height;
            result.frame.rgb=item.pixels;
        }
        result.frame.popup=surface.popup;
        result.frame.popupDepth=surface.depth;
        result.frame.rootWidth=item.owner.width;
        result.frame.rootHeight=item.owner.height;
        Session probe(cfg,hooks);
        probe.root=root;
        probe.validateFrame(result.frame);
        require(!item.png || fingerprint(result.frame)==item.fp,"ERR_ENGINE_PREVIEW_MISMATCH");
        poll();
        // Pause can precede the first stable capture and restore(). Read old
        // rules without advancing the live session or marking any action tried.
        if (nodes.empty()) {
            probe.programDir=programDir;
            probe.blocks=blocks;
            probe.identify();
            if (fs::exists(probe.cacheFile)) probe.restore();
            outcomes=probe.outcomes;
            cacheFile=probe.cacheFile;
            identity=probe.identity;
        }
        Node source;
        source.surface=surface;
        source.fp=item.fp;
        const auto& graph=nodes.empty() ? probe.nodes : nodes;
        for (int i=0; i<int(graph.size()); ++i) {
            const auto& node=graph[i];
            if (!(node.surface==source.surface) || !matches(node.fp,source.fp)) continue;
            source = node;
            // The learned picture can be similar to the frozen image without
            // matching the one used for K. Use the actual preview for user rules.
            source.fp=item.fp;
            result.screenName=statusJoin(result.screenName,
                statusMessage("INFO_ENGINE_PREVIEW_LABEL",node.ready ? number(i)+" "+node.label : number(i)));
            result.boxes = boxesFor(&source);
            break;
        }
        if (result.boxes.empty()) result.boxes=boxesFor(&source);
        result.nextAvailable=pages[target]<0 && canSelectNext(source);
        position=target;
        preview = std::move(source);
        return result;
    }

    // 0.6.18 stored user exclusions both in the rule table and as a
    // non-reversible cached risk. Separate these before removing a rule,
    // including compatible route caches for other masks and resolutions.
    void separateLegacyRules(bool global) {
        if (cfg.sizeScoped) return; // Never rewrite an older flat profile.
        const auto convert=[&](const fs::path& file) {
            auto original=readStored(file,true);
            if (original.value("manualOverlay",false) || original.at("version")!=Version) return;
            const auto& id=original.at("identity");
            if (id.value("app","")!=identity.at("app") || id.value("input","")!="system-mouse") return;
            Config saved=cfg;
            saved.mode="replay";
            saved.mask=integer(id.at("mask"));
            if (saved.mask<0 || saved.mask>50) return;
            Hooks passive;
            Session cache(saved,passive);
            cache.programDir=programDir;
            cache.root={integer(id.at("width")),integer(id.at("height"))};
            cache.identify();
            if (!(cache.root.valid() && cache.identity==id && cache.cacheFile==file)) return;
            cache.blocks=blocks;
            cache.restore();
            auto db=original;
            bool changed=false;
            for (std::size_t i=0;i<cache.nodes.size();++i) {
                auto& rows=db.at("nodes").at(i).at("actions");
                const auto& actions=cache.nodes[i].actions;
                for (std::size_t j=0;j<actions.size();++j) {
                    const auto& a=actions[j];
                    auto& row=rows.at(j);
                    if (a.scope==BlockScope::None || a.risk=="block" || row.at("risk")!="block") continue;
                    row["risk"]=a.risk;
                    if (a.verify) row["verify"]=true;
                    changed=true;
                }
            }
            if (!changed) return;
            db["manualOverlay"]=true;
            require(readStored(file,true)==original,"ERR_ENGINE_PATH_CHANGED");
            writeFile(file,dump(db));
        };
        if (global) {
            for (const auto& item : fs::directory_iterator(programDir)) {
                const auto& file=item.path();
                if (file.extension()!=".json" || file.filename().u8string().rfind("flow_",0)!=0 ||
                    item.is_symlink() || !item.is_regular_file()) continue;
                poll();
                convert(file);
            }
        } else if (fs::exists(cacheFile)) convert(cacheFile);
    }

    bool allowedField(const Node& n,const Action& a) const {
        const auto unsafe=[&](const Node& src) {
            for (const auto& b:boxesFor(&src))
                if ((b.risk=="block" || b.minimize || b.maximize) &&
                    b.left<=a.x && a.x<b.right && b.top<=a.y && a.y<b.bottom) return true;
            return false;
        };
        if (unsafe(n)) return false;
        for (const auto& node:nodes) if (node.surface==n.surface && matches(n.fp,node.fp) &&
                                          unsafe(node)) return false;
        return true;
    }

    std::size_t queuedCount() const {
        return std::count_if(bindings.begin(),bindings.end(),[](const Binding& b){return b.queued;});
    }

    void queueForm(const Binding& anchor) {
        Node form;
        const auto& a=anchor.screen.area;
        form.surface={a.width,a.height,a.popup,anchor.screen.depth};
        form.fp=anchor.screen.fp;
        for (auto& b:bindings)
            b.queued=b.owner==anchor.owner && b.clientId==anchor.clientId &&
                     b.screen.applies(form,cfg.mask);
    }

    // A changed light background may be focus. Large changes in foreground
    // ink on a previously empty field merit a stop before appending text.
    static bool suspectExistingText(const ScreenBlock& k,const Bytes& fp) {
        const auto& a=k.area;
        int ink=0;
        for (int y=0;y<MapH;++y) for (int x=0;x<MapW;++x) {
            if (x*a.width/MapW<a.left+1 || (x+1)*a.width/MapW>a.right-1 ||
                y*a.height/MapH<a.top+1 || (y+1)*a.height/MapH>a.bottom-1) continue;
            const int p=3*(y*MapW+x);
            const int prior=int(k.fp[p])+k.fp[p+1]+k.fp[p+2];
            const int live=int(fp[p])+fp[p+1]+fp[p+2];
            if (std::min(prior,live)<420 && std::abs(prior-live)>135 && ++ink>=2) return true;
        }
        return false;
    }

    // Check for visible input before masking the frame for comparison. Ignore
    // a uniform focus tint, border and narrow caret. Do not read back text.
    bool visibleResponse(const Image& im,const ProgramBlock& r) const {
        const auto& blank=beforeText->pixels;
        const int margin=std::min({3,(r.right-r.left)/6,(r.bottom-r.top)/6});
        int base=0,vote=0;
        auto visit=[&](const auto& fn) {
            for (int y=r.top+margin;y<r.bottom-margin;++y) {
                auto p=(std::size_t(y)*im.width+r.left+margin)*3;
                for (int x=r.left+margin;x<r.right-margin;++x,p+=3) {
                    const int d=int(im.rgb[p])+2*im.rgb[p+1]+im.rgb[p+2]-
                                int(blank[p])-2*blank[p+1]-blank[p+2];
                    fn(x,d);
                }
            }
        };
        visit([&](int,int d) {
            if (!vote) base=d;
            vote+=std::abs(d-base)<48 ? 1 : -1;
        });
        int lo=r.right,hi=-1,count=0;
        visit([&](int x,int d) {
            if (std::abs(d-base)<100) return;
            lo=std::min(lo,x);hi=std::max(hi,x);++count;
        });
        return count>=5 && hi-lo>1;
    }

    bool playbackForms() const {
        return cfg.systemMouse && !cfg.observeOnly && hooks.askValue && hooks.resumeAfterValue &&
               hooks.pauseRequest && hooks.paused && hooks.typeText && hooks.pauseAfterText && hooks.perform;
    }
    // Screen rules are durable. Only the selected target owns values. The prompt
    // is a K1QC private overlay on the blank form, never a target capture.
    std::shared_ptr<KeyboardText> askField(const Node& form,const Image& blank,
                                          const Action& area,int index,int count) {
        PauseResult r;
        r.frame=blank;
        r.current=true;
        r.asking=true;
        r.boxes=boxesFor(&form);
        r.inputArea=area;
        r.inputIndex=index;r.inputTotal=count;
        r.screenName=statusMessage("INFO_ENGINE_TEXT_PROMPT",std::to_string(index),std::to_string(count));
        st.reason=r.screenName;
        poll();
        pausedAt=Clock::now();
        st.phase="paused";
        hooks.askValue(std::move(r));
        publish(true);
        std::shared_ptr<KeyboardText> answer;
        while (paused()) {
            poll();
            auto e=hooks.pauseRequest();
            if (e.op==PauseEdit::Op::Value || e.op==PauseEdit::Op::DismissValue) {
                if (e.op==PauseEdit::Op::Value && e.keyboard &&
                    KeyboardText::valid(e.keyboard->value.data(),e.keyboard->value.size()))
                    answer=std::move(e.keyboard);
                break;
            }
            if (e.op!=PauseEdit::Op::None) break;
            publish();
            std::this_thread::sleep_for(20ms);
        }
        pausedTime+=Clock::now()-*pausedAt;
        pausedAt.reset();
        poll();
        if (!answer || !paused()) {
            holdKeyboard("INFO_ENGINE_TEXT_CANCELLED");
            return {};
        }
        hooks.resumeAfterValue();
        st.phase="running";
        st.reason="INFO_ENGINE_FIELD_CHECK";
        publish(true);
        return answer;
    }

    bool formHere(const Node& page) const {
        const auto onPage=[&](const ScreenBlock& b){return blocks.visible(b,page,cfg.mask);};
        return std::any_of(blocks.keyboard.begin(),blocks.keyboard.end(),onPage) ||
               std::any_of(blocks.next.begin(),blocks.next.end(),onPage);
    }

    static Bytes cropField(const Image& im,const ProgramBlock& a) {
        const int stride=(a.right-a.left)*3;
        Bytes pixels(std::size_t(stride)*(a.bottom-a.top));
        for (int y=a.top;y<a.bottom;++y)
            std::copy_n(im.rgb.data()+(std::size_t(y)*im.width+a.left)*3,stride,
                        pixels.data()+std::size_t(y-a.top)*stride);
        return pixels;
    }

    static bool sameBlank(const Image& im,const ProgramBlock& a,const Bytes& reference) {
        Image field;
        field.width=a.right-a.left; field.height=a.bottom-a.top;
        field.rgb=cropField(im,a);
        if (reference==field.rgb) return true;
        const int w=field.width,h=field.height;
        normalizeFocus(field,{w,h,false,0,0,w,h},reference);
        // Only a thin caret can move inside an otherwise unchanged field.
        int left=w,right=-1;
        const int margin=std::min({3,w/6,h/6});
        for (int y=margin;y<h-margin;++y) for (int x=margin;x<w-margin;++x) {
            const auto p=(std::size_t(y)*w+x)*3;
            int diff=0;
            for (int c=0;c<3;++c) diff+=std::abs(int(reference[p+c])-field.rgb[p+c]);
            if (diff<48) continue;
            left=std::min(left,x);right=std::max(right,x);
            if (right-left>1) return false;
        }
        return true;
    }

    bool consumed() const {
        return std::any_of(visits.begin(),visits.end(),[](const auto& v){return v.shown;});
    }
    bool reserved(const Action& a) const {
        for (const auto& v:visits) if (v.shown && v.page.surface==active) {
            if (v.button.hits(active,a)) return true;
            for (const auto& b:v.fields) if (b.hits(active,a)) return true;
        }
        return false;
    }

    // At most one ticket per visit. No learned action may submit the form.
    // No gesture is sent until every independent K has a confirmed value.
    bool handleSaved(const Image& im,const Bytes& fp,bool redraw=false) {
        if (!playbackForms() || (!redraw && (beforeText || consumed())) || paused() ||
            (blocks.keyboard.empty() && blocks.next.empty())) return false;
        Node form;
        form.surface=active;form.fp=fp;
        if (!formHere(form)) return false;
        auto hold=[&](const std::string& why) {
            holdKeyboard(why);
            return true;
        };
        if (!im.clientId || readBlocks(programDir,cfg.sizeScoped)!=blocks)
            return hold("ERR_ENGINE_FORM_CHANGED");
        const auto onPage=[&](const ScreenBlock& b){return blocks.visible(b,form,cfg.mask);};
        std::vector<const ScreenBlock*> keys;
        const ScreenBlock* next=nullptr;
        for (const auto& b:blocks.next) if (onPage(b)) {
            if (next || !allowedNext(form,b.area.box(active)))
                return hold("ERR_ENGINE_NEXT_CONFLICT");
            next=&b;
        }
        for (const auto& k:blocks.keyboard) if (onPage(k)) {
            const auto& r=k.area;
            if (suspectExistingText(k,fp))
                return hold("ERR_ENGINE_FIELD_CLEAR");
            if (!allowedField(form,r.box(active)))
                return hold("ERR_ENGINE_FIELD_BLOCKED");
            for (const auto* f:keys) {
                const auto& b=f->area;
                if (b.left<r.right && b.right>r.left && b.top<r.bottom && b.bottom>r.top)
                    return hold("ERR_ENGINE_FIELD_OVERLAP");
            }
            keys.push_back(&k);
        }
        if (keys.empty()) return hold("ERR_ENGINE_NEXT_NO_FIELDS");
        if (cfg.maxInputs>0 && cfg.maxInputs-st.actions<int(keys.size())+(next?1:0))
            throw End{"done","DONE_ENGINE_INPUT_BUDGET"};
        std::sort(keys.begin(),keys.end(),[](const ScreenBlock* a,const ScreenBlock* b) {
            return a->area.top!=b->area.top ? a->area.top<b->area.top : a->area.left<b->area.left;
        });
        // Prepare all bindings privately. Dismissal drops the pending batch.
        std::vector<Binding> draft;
        std::vector<FieldAnswer> batch;
        for (const auto* k:keys) {
            const auto a=k->area.box(active);
            auto tile=patch(im,a.x,a.y);
            const auto saved=std::find_if(answers.begin(),answers.end(),[&](const FieldAnswer& entry){
                if (!(entry.rule==*k) || !(entry.owner==root)) return false;
                // An owned dialog may be recreated. Only reuse on an exact
                // blank rule in this target, never on a changed main client.
                return entry.client==im.clientId || (active.popup && k->fp==fp &&
                       cropField(im,k->area)==*entry.blank);
            });
            std::shared_ptr<KeyboardText> text;
            if (saved!=answers.end()) {
                if (!sameBlank(im,k->area,*saved->blank))
                    return hold("ERR_ENGINE_FIELD_MISMATCH");
                text=saved->value;
            } else {
                text=askField(form,im,a,int(draft.size())+1,int(keys.size()));
                if (!text) return true;
            }
            batch.push_back({*k,root,im.clientId,std::make_shared<Bytes>(cropField(im,k->area)),text});
            draft.push_back({{k->area,active.depth,cfg.mask,fp},root,im.clientId,
                             std::move(tile),std::move(text),true});
        }
        nextClick.reset();
        if (next) {
            const auto tap=next->area.box(active);
            auto tile=patch(im,tap.x,tap.y);
            if (!next->tile.empty() && !matches(next->tile,tile,true))
                return hold("ERR_ENGINE_NEXT_MOVED");
            nextClick=NextClick{{next->area,active.depth,cfg.mask,fp},root,im.clientId,std::move(tile)};
        }
        for (auto& field:batch) {
            answers.erase(std::remove_if(answers.begin(),answers.end(),[&](const auto& entry){
                return entry.rule==field.rule;
            }),answers.end());
            answers.push_back(std::move(field));
        }
        bindings=std::move(draft);
        resumeKeyboard();
        return true;
    }

    // A persistent K without this run's value cannot be silently omitted
    // when another K arms the same form.
    bool completeForm(const Node& form,const Surface& owner,long long client) const {
        const auto queued=queuedCount();
        const bool sent=beforeText && !queued;
        std::size_t count=0;
        for (const auto& k:blocks.keyboard) if (blocks.visible(k,form,cfg.mask)) {
            if (!allowedField(form,k.area.box(form.surface))) return false;
            ++count;
            if (std::none_of(bindings.begin(),bindings.end(),[&](const Binding& b) {
                return b.text && b.owner==owner && b.clientId==client && b.screen.area==k.area &&
                    b.screen.applies(form,cfg.mask) && (sent ?
                    std::find(filled.begin(),filled.end(),k.area)!=filled.end() : b.queued);
            })) return false;
        }
        return count && count==(sent ? filled.size() : queued);
    }

    bool canSelectNext(const Node& form) const {
        if (playbackForms() && !beforeText)
            return frozen && frozen->clientId && std::any_of(blocks.keyboard.begin(),blocks.keyboard.end(),
                [&](const ScreenBlock& k){return blocks.visible(k,form,cfg.mask);});
        return hooks.perform && !cfg.observeOnly && frozen && frozen->clientId && (!nextAttempted || queuedCount()) &&
            (beforeText || queuedCount()) && completeForm(form,frozen->owner,frozen->clientId);
    }

    bool allowedNext(const Node& form,const Action& target) const {
        if (!allowedField(form,target)) return false;
        for (const auto& k:blocks.keyboard) if (blocks.visible(k,form,cfg.mask)) {
            const auto& r=k.area;
            if (target.left<r.right && target.right>r.left &&
                target.top<r.bottom && target.bottom>r.top) return false;
        }
        return true;
    }

    // Only replace pixels inside previously filled, explicitly selected fields.
    // Everything else, including the next target, is checked against the blank
    // form before each click. No intermediate frame enters the graph or history.
    void concealFilled(Image& live) const {
        if (!beforeText || !(beforeText->surface==active)) return;
        for (const auto& b:filled) for (int y=b.top;y<b.bottom;++y) {
            const auto at=(std::size_t(y)*live.width+b.left)*3;
            std::copy_n(beforeText->pixels.data()+at,(b.right-b.left)*3,live.rgb.data()+at);
        }
    }

    // Moving focus to a field can remove the pale highlight from a different
    // field. Normalize a uniform light background change only, provided that
    // its labels, icons and other foreground pixels still match. Never erase
    // a later field just because its position was previously registered.
    static void normalizeFocus(Image& live,const ProgramBlock& b,const Bytes& ref) {
        const int w=b.right-b.left,h=b.bottom-b.top;
        if (w<12 || h<12) return;
        const auto visit=[&](int margin,const auto& fn) {
            for (int y=b.top+margin;y<b.bottom-margin;++y) {
                auto p=(std::size_t(y)*live.width+b.left+margin)*3;
                for (int x=b.left+margin;x<b.right-margin;++x,p+=3)
                    fn(p,x,y);
            }
        };
        // Majority vote on the old/new background pair. A uniform image is
        // insufficient evidence; both colors must belong to a light field.
        std::size_t sample=0;
        unsigned char tone[3]={};
        int vote=0;
        const auto background=[&](std::size_t p) {
            for (int c=0;c<3;++c)
                if (std::abs(int(ref[p+c])-ref[sample+c])>3 ||
                    std::abs(int(live.rgb[p+c])-tone[c])>3) return false;
            return true;
        };
        visit(3,[&](std::size_t p,int,int) {
            if (!vote) {
                sample=p;
                std::copy_n(live.rgb.data()+p,3,tone);
            }
            vote+=background(p)?1:-1;
        });
        int difference=0;
        for (int c=0;c<3;++c) {
            const int prev=ref[sample+c],now=live.rgb[sample+c];
            if (std::min(prev,now)<142 || std::abs(prev-now)>100) return;
            difference+=std::abs(prev-now);
        }
        if (difference<12) return;
        int flat=0,ink=0,changed=0;
        visit(3,[&](std::size_t p,int,int) {
            if (background(p)) {++flat;return;}
            int contrast=0,nowContrast=0,delta=0;
            for (int c=0;c<3;++c) {
                contrast+=std::abs(int(ref[p+c])-ref[sample+c]);
                nowContrast+=std::abs(int(live.rgb[p+c])-tone[c]);
                delta+=std::abs(int(ref[p+c])-live.rgb[p+c]);
            }
            if (std::max(contrast,nowContrast)>120 && delta<48) ++ink;
            if (delta>std::max(90,difference+30)) ++changed;
        });
        if (flat*2<(w-6)*(h-6) || ink<8 || changed>2*h) return;
        // A few outline pixels and the caret can move with focus. Keep the
        // entire foreground for the ordinary patch and screen comparisons.
        visit(0,[&](std::size_t p,int x,int y) {
            if (x>=b.left+3 && x<b.right-3 && y>=b.top+3 && y<b.bottom-3 && !background(p)) return;
            std::copy_n(ref.data()+p,3,live.rgb.data()+p);
        });
    }

    // A redraw edits the original empty form, never the live, possibly
    // sensitive pixels. Check the full old fields, not just their centres.
    // A thin caret may blink. A uniform focus tint can be normalised, but
    // even a short value elsewhere in the field must not be appended to.
    bool blankAgain(Image& live) const {
        if (!beforeText || !(beforeText->surface==active) || beforeText->clientId!=live.clientId ||
            !(beforeText->owner==root)) return false;
        for (const auto& b:filled) {
            normalizeFocus(live,b,beforeText->pixels);
            int left=b.right,right=-1;
            const int margin=std::min({3,(b.right-b.left)/6,(b.bottom-b.top)/6});
            for (int y=b.top+margin;y<b.bottom-margin;++y) {
                auto p=(std::size_t(y)*live.width+b.left+margin)*3;
                for (int x=b.left+margin;x<b.right-margin;++x,p+=3) {
                    int diff=0;
                    for (int c=0;c<3;++c)
                        diff+=std::abs(int(live.rgb[p+c])-beforeText->pixels[p+c]);
                    if (diff<48) continue;
                    left=std::min(left,x);
                    right=std::max(right,x);
                    if (right-left>1) return false;
                }
            }
        }
        return matches(beforeText->fp,fingerprint(live));
    }

    // Compare the form outside the text itself, tolerating a caret, a clock,
    // a small notification or a soft keyboard below the field. Never treat
    // a keypress as proof that the app accepted or submitted the value.
    static bool formVisible(const HistoryFrame& blank,const std::vector<ProgramBlock>& fields,
                            const Surface& s,const Bytes& fp) {
        if (!(s==blank.surface) || fields.empty()) return false;
        const auto& r=fields.front();
        const auto& original=blank.fp;
        if (matches(original,fp)) return true;
        // Ignore the selected fields themselves. An error banner at the
        // top or a soft keyboard below them does not dismiss the form.
        int above=0,below=0,changedAbove=0,changedBelow=0;
        for (int y=0; y<MapH; ++y) for (int x=0; x<MapW; ++x) {
            const int top=y*s.height/MapH;
            if (std::any_of(fields.begin(),fields.end(),[&](const ProgramBlock& box) {
                return (x+1)*s.width/MapW>=box.left && x*s.width/MapW<box.right &&
                    (y+1)*s.height/MapH>=box.top && top<box.bottom;
            })) continue;
            const int i=(y*MapW+x)*3;
            const bool diff=std::abs(fp[i]-original[i])+std::abs(fp[i+1]-original[i+1])+
                std::abs(fp[i+2]-original[i+2])>60;
            if (top<=r.bottom+s.height/10) {++above; changedAbove+=diff;}
            if (top>=r.top) {++below; changedBelow+=diff;}
        }
        return (above>0 && changedAbove*25<=above) ||
            (below>MapW*MapH/5 && changedBelow*40<=below);
    }

    static FieldMark fieldMark(const Image& im,const ProgramBlock& b) {
        const int w=b.right-b.left,h=b.bottom-b.top;
        FieldMark result{reduce(im,b.left,b.top,w,h,TileW,TileH),Bytes(TileW*TileH)};
        // Detect strokes before reducing the tile. Otherwise thin type can
        // disappear when a field loses its focus colour after the click.
        const int margin=std::min({3,w/6,h/6});
        int histogram[256]={},bg=0;
        auto scan=[&](const auto& fn) {
            for (int y=margin;y<h-margin;++y) {
                auto p=(std::size_t(y+b.top)*im.width+b.left+margin)*3;
                for (int x=margin;x<w-margin;++x,p+=3)
                    fn(x,y,(int(im.rgb[p])+2*im.rgb[p+1]+im.rgb[p+2])/4);
            }
        };
        scan([&](int,int,int tone) {
            ++histogram[tone];
            if (histogram[tone]>histogram[bg]) bg=tone;
        });
        scan([&](int x,int y,int tone) {
            if (std::abs(tone-bg)<64) return;
            auto& count=result.strokes[(y*TileH/h)*TileW+x*TileW/w];
            if (count<255) ++count;
        });
        return result;
    }

    static bool sameMark(const FieldMark& a,const FieldMark& b) {
        if (matches(a.colours,b.colours,true)) return true;
        int ink=0,common=0;
        for (std::size_t i=0;i<a.strokes.size();++i) {
            ink+=std::max(a.strokes[i],b.strokes[i]);
            common+=std::min(a.strokes[i],b.strokes[i]);
        }
        return common>=5 && common*4>=ink*3;
    }

    // A result list can update around a field, a new page can replace the
    // whole window, or a dialog can open. The normal tap observer handles
    // all of them. Restore only known K pixels before any analysis or storage.
    bool protectInputs(Image& im,const Surface& surface,bool live=true) {
        if (visits.empty() && (!playbackForms() || blocks.keyboard.empty())) return true;
        if (live) for (auto& v:visits) v.shown=false;
        Node frame;
        frame.fp=fingerprint(im);
        frame.surface=surface;
        const auto here=[&](const ScreenBlock& b){return blocks.visible(b,frame,cfg.mask);};
        const bool registered=std::any_of(blocks.keyboard.begin(),blocks.keyboard.end(),here);
        for (auto& v:visits) {
            if (!(surface==v.page.surface) || v.page.clientId!=im.clientId) continue;
            bool same=matches(v.page.fp,frame.fp);
            if (registered && !same) {
                // Even a small title change can identify a different saved screen.
                Node saved;
                saved.surface=surface; saved.fp=v.page.fp;
                same=std::any_of(blocks.keyboard.begin(),blocks.keyboard.end(),[&](const ScreenBlock& k){
                    return here(k) && blocks.visible(k,saved,cfg.mask);
                });
                if (!same) continue;
            }
            bool retained=false;
            for (std::size_t i=0;i<v.fields.size();++i)
                if (sameMark(v.marks[i],fieldMark(im,v.fields[i])) &&
                    (!v.away || !sameBlank(im,v.fields[i],*v.blanks[i]))) {retained=true;break;}
            if (v.away && !retained) continue;
            if (!same && !retained && !formVisible(v.page,v.fields,surface,frame.fp)) continue;
            if (live) v.shown=true;
            for (std::size_t i=0;i<v.fields.size();++i) {
                const auto& b=v.fields[i];
                const int stride=(b.right-b.left)*3;
                for (int y=b.top;y<b.bottom;++y)
                    std::copy_n(v.blanks[i]->data()+std::size_t(y-b.top)*stride,stride,
                                im.rgb.data()+(std::size_t(y)*im.width+b.left)*3);
            }
            return true;
        }
        // Never archive a prefilled return through the normal graph path.
        if (registered && playbackForms()) for (const auto& k:blocks.keyboard) if (here(k)) {
            if (suspectExistingText(k,frame.fp)) return false;
            for (const auto& old:answers)
                if (old.rule==k && !sameBlank(im,k.area,*old.blank)) return false;
        }
        return true;
    }

    void finishFields() {
        filled.clear();
        beforeText.reset();
        nextClick.reset();
        nextAttempted=false;
        replanAfterText=true;
    }

    void holdKeyboard(const std::string& reason) {
        st.reason=reason;
        hooks.pauseAfterText();
        poll();
        if (!paused()) throw End{"stopped",reason};
        st.phase="paused";
        publish(true);
    }

    // Only for hand-off to the operator (no arrow or uncertain delivery).
    // A successful tap never enters this path.
    void checkManualCompletion() {
        Node original;
        original.surface=beforeText->surface;
        original.fp=beforeText->fp;
        const bool removed=std::none_of(blocks.keyboard.begin(),blocks.keyboard.end(),
            [&](const ScreenBlock& b){return b.applies(original,cfg.mask);});
        Bytes previous;
        Surface prior;
        long long client=0;
        for (int i=0;i<2;++i) {
            std::this_thread::sleep_for(100ms);
            poll();
            if (paused()) return;
            Image im;
            try {
                im=hooks.capture();
                validateFrame(im);
            } catch (const std::exception&) {
                poll();
                holdKeyboard("INFO_ENGINE_CHECK_TARGET");
                return;
            }
            const auto fp=fingerprint(im);
            if (!im.clientId || (i && (client!=im.clientId || !(prior==active) || !matches(previous,fp))) ||
                (!(removed && blankAgain(im)) && formVisible(*beforeText,filled,active,fp))) {
                holdKeyboard(removed ? "INFO_ENGINE_CLEAR_OR_CLOSE" :
                    nextAttempted ? "INFO_ENGINE_VERIFY_CLICK" :
                    "INFO_ENGINE_SET_NEXT");
                return;
            }
            previous=fp;prior=active;client=im.clientId;
        }
        finishFields();
        if (cfg.maxInputs>0 && st.actions>=cfg.maxInputs) throw End{"done","DONE_ENGINE_INPUT_LIMIT"};
    }

    void clickAfterText() {
        // Consume this permission before any platform call, even on an error.
        const auto choice=std::move(*nextClick);
        nextClick.reset();
        outlines();
        if (cfg.maxInputs>0 && st.actions>=cfg.maxInputs) throw End{"done","DONE_ENGINE_INPUT_LIMIT"};
        auto tap=choice.screen.area.box(beforeText->surface);
        tap.label="입력 후 클릭";
        tap.risk="safe";
        tap.x2=tap.x; tap.y2=tap.y;
        InputVisit visit;
        visit.page.surface=beforeText->surface;
        visit.page.clientId=beforeText->clientId;
        visit.page.fp=beforeText->fp;
        visit.fields=filled;
        visit.button=choice.screen.area;
        bool unchanged=false;
        try {
            int confirmed=0;
            for (int i=0;i<8 && confirmed<2;++i) {
                std::this_thread::sleep_for(100ms);
                poll();
                require(!paused());
                auto live=hooks.capture();
                validateFrame(live);
                require(choice.clientId && live.clientId==choice.clientId && choice.owner==root &&
                        beforeText->clientId==live.clientId && beforeText->surface==active);
                if (playbackForms() && std::any_of(filled.begin(),filled.end(),
                    [&](const ProgramBlock& b){return !visibleResponse(live,b);})) {
                    unchanged=true;confirmed=0;continue;
                }
                unchanged=false;
                Node original;
                original.surface=visit.page.surface;original.fp=visit.page.fp;
                if (confirmed==1) for (const auto& b:filled) {
                    visit.marks.push_back(fieldMark(live,b));
                    const auto saved=std::find_if(answers.begin(),answers.end(),[&](const auto& item){
                        return item.rule.area==b && item.client==live.clientId &&
                            blocks.visible(item.rule,original,cfg.mask);
                    });
                    if (saved!=answers.end()) visit.blanks.push_back(saved->blank);
                    else {
                        Image blank;
                        blank.width=active.width; blank.height=active.height; blank.rgb=beforeText->pixels;
                        visit.blanks.push_back(std::make_shared<Bytes>(cropField(blank,b)));
                    }
                }
                concealFilled(live);
                Node form;
                form.surface=active;
                form.fp=fingerprint(live);
                require(choice.screen.applies(form,cfg.mask) && matches(form.fp,beforeText->fp) &&
                        matches(choice.tile,patch(live,tap.x,tap.y),true) && allowedNext(form,tap) &&
                        completeForm(form,root,live.clientId));
                ++confirmed;
            }
            require(confirmed==2);
            require(readBlocks(programDir,cfg.sizeScoped)==blocks && (!hooks.prepareInput || hooks.prepareInput()));
            poll();
            require(!paused());
            nextAttempted=true;
            hooks.perform(tap);
        } catch (const End&) { throw; }
        catch (...) {
            poll();
            const auto reason=unchanged ? "ERR_ENGINE_FIELD_UNCHANGED" :
                nextAttempted ? "ERR_ENGINE_NEXT_UNCONFIRMED" :
                "ERR_ENGINE_NEXT_HELD";
            event("keyboard_held",-1,-1,tap.label,0,reason);
            holdKeyboard(reason);
            return;
        }
        ++st.actions;
        event("keyboard_next",-1,-1,tap.label,0,"INFO_EVENT_FOLLOWUP");
        visits.erase(std::remove_if(visits.begin(),visits.end(),[&](const auto& old){
            return old.page.surface==visit.page.surface && old.fields==visit.fields &&
                (matches(old.page.fp,visit.page.fp) || old.page.clientId!=visit.page.clientId);
        }),visits.end());
        visits.push_back(std::move(visit));
        pendingTap=beforeText->fp;
        finishFields();
        st.reason="INFO_ENGINE_NEXT_CHECK";
        publish(true);
    }

    // Called only on the worker, outside paused time. No wait()/capture()
    // recursion, no model analysis, snapshots or navigation learning here.
    void resumeKeyboard() {
        poll();
        if (beforeText && !queuedCount()) {
            if (nextClick) clickAfterText();
            else checkManualCompletion();
            return;
        }
        const auto anchor=std::find_if(bindings.begin(),bindings.end(),[](const Binding& b){return b.queued;});
        if (anchor==bindings.end()) return;
        Node form;
        const auto& box=anchor->screen.area;
        form.surface={box.width,box.height,box.popup,anchor->screen.depth};
        form.fp=anchor->screen.fp;
        if (!completeForm(form,anchor->owner,anchor->clientId)) {
            nextClick.reset();
            holdKeyboard("INFO_ENGINE_MISSING_VALUES");
            return;
        }
        std::vector<const Binding*> pending;
        for (auto& b:bindings) if (std::exchange(b.queued,false)) pending.push_back(&b);
        if (pending.empty()) return;
        require(hooks.typeText && hooks.pauseAfterText,"ERR_ENGINE_TEXT_UNAVAILABLE");
        std::sort(pending.begin(),pending.end(),[](const Binding* a,const Binding* b) {
            const auto& x=a->screen.area;
            const auto& y=b->screen.area;
            return x.top!=y.top ? x.top<y.top : x.left<y.left;
        });
        // Never intentionally leave a partially filled form at the input cap.
        if (cfg.maxInputs>0 && cfg.maxInputs-st.actions<int(pending.size())+(nextClick ? 1 : 0))
            throw End{"done","DONE_ENGINE_INPUT_BUDGET"};
        const bool redrawing=beforeText.has_value();
        bool attempted=false;
        try {
            filled.reserve(pending.size());
            for (std::size_t index=0;index<pending.size();++index) {
                const auto& b=*pending[index];
                require(b.text && readBlocks(programDir,cfg.sizeScoped)==blocks);
                Action tap;
                for (int i=0;i<2;++i) {
                    std::this_thread::sleep_for(100ms);
                    poll();
                    require(!paused());
                    auto live=hooks.capture();
                    validateFrame(live);
                    require(root==b.owner && b.clientId==live.clientId && live.clientId &&
                            active==Surface{b.screen.area.width,b.screen.area.height,
                                            b.screen.area.popup,b.screen.depth});
                    if (!index && redrawing && !blankAgain(live)) {
                        // Keep the new draft and private guard intact. Another
                        // Continue still performs both fresh checks before typing.
                        for (auto& entry:bindings)
                            entry.queued=std::find(pending.begin(),pending.end(),&entry)!=pending.end();
                        holdKeyboard("INFO_ENGINE_CLEAR_FIELDS");
                        return;
                    }
                    if (index) {
                        require(beforeText && beforeText->clientId==live.clientId && beforeText->surface==active);
                        concealFilled(live);
                        for (std::size_t j=index;j<pending.size();++j)
                            normalizeFocus(live,pending[j]->screen.area,beforeText->pixels);
                    }
                    Node screen;
                    screen.surface=active;
                    screen.fp=fingerprint(live);
                    require(b.screen.applies(screen,cfg.mask));
                    // Validate the entire set before the very first delivery,
                    // then authorize the next field again on a fresh capture.
                    const auto check=[&](const Binding& field) {
                        const auto target=field.screen.area.box(active);
                        require(field.text && field.clientId==live.clientId && root==field.owner &&
                                field.screen.applies(screen,cfg.mask) &&
                                matches(field.tile,patch(live,target.x,target.y),true) &&
                                allowedField(screen,target));
                        return target;
                    };
                    if (!index)
                        for (std::size_t j=1;j<pending.size();++j) check(*pending[j]);
                    tap=check(b);
                    if (!index && i==1 && !redrawing)
                        beforeText=HistoryFrame{active,root,std::move(screen.fp),std::move(live.rgb),
                                                false,false,live.clientId};
                }
                require(!hooks.prepareInput || hooks.prepareInput());
                poll();
                require(!paused());
                tap.label="사용자 지정 텍스트입력";
                tap.risk="safe";
                tap.x2=tap.x; tap.y2=tap.y;
                if (!index && redrawing) {
                    filled.clear();
                    nextAttempted=false;
                }
                attempted=true;
                hooks.typeText(tap,b.text->value);
                ++st.actions;
                filled.push_back(b.screen.area);
                delivered.reset();
                deliveredFrame={};
                event("keyboard_sent",-1,-1,"텍스트입력",0,
                    statusMessage("INFO_EVENT_SENT",std::to_string(index+1),std::to_string(pending.size())));
            }
        } catch (const End&) {
            throw;
        } catch (...) {
            // Once even one click may have reached the target, stop. Never
            // retry an uncertain field or inspect a partially filled form.
            poll();
            if (attempted && hooks.diagnostics && hooks.diagnostics->virtualMouse)
                throw End{"stopped","ERR_TEXT_FOCUS_INTERRUPTED"};
            if (attempted) throw End{"stopped","ERR_TEXT_INTERRUPTED"};
            if (!redrawing) beforeText.reset();
            nextClick.reset();
            for (auto& b:bindings)
                if (std::find(pending.begin(),pending.end(),&b)!=pending.end()) b.text.reset();
            bindings.erase(std::remove_if(bindings.begin(),bindings.end(),
                           [](const Binding& b){return !b.text;}),bindings.end());
            const std::string reason="ERR_ENGINE_TEXT_HELD";
            event("keyboard_held",-1,-1,"",0,reason);
            holdKeyboard(reason);
            return;
        }
        if (nextClick) clickAfterText();
        else holdKeyboard(statusMessage("INFO_ENGINE_FIELDS_FILLED",std::to_string(filled.size())));
    }

    void previewOutlines() {
        // Never project a historical dialog's controls onto the live owner.
        if (!frozen) outlines();
        else if (hooks.outline) {
            const auto live=std::find_if(nodes.begin(),nodes.end(),[&](const Node& n) {
                return n.surface==frozen->surface && matches(n.fp,frozen->fp);
            });
            if (live!=nodes.end()) {
                marked=&*live;
                auto current=*live;
                current.fp=frozen->fp;
                hooks.outline(boxesFor(&current));
            }
            else {
                Node visible;
                visible.surface=frozen->surface;
                visible.fp=frozen->fp;
                marked=nullptr;
                // A pause may precede restore(). Preserve the probe's learned
                // controls rather than momentarily dropping every other marker.
                if (preview->surface==visible.surface && matches(preview->fp,visible.fp))
                    hooks.outline(boxesFor(&*preview));
                else hooks.outline(boxesFor(&visible));
            }
        }
    }

    // Keep the per-screen target after its transient click has been consumed.
    PauseResult saveNext(const ProgramBlock& region,bool remove) {
        const auto& surface=preview->surface;
        require(paused() && position==0 && !pages.empty() && pages.front()<0 && frozen,
                "ERR_ENGINE_CURRENT_ONLY");
        poll();
        auto updated=blocks;
        auto& targets=updated.next;
        const auto match=[&](const ScreenBlock& b) {
            return blocks.visible(b,*preview,cfg.mask) && (!remove || b.area==region);
        };
        targets.erase(std::remove_if(targets.begin(),targets.end(),match),targets.end());
        std::optional<NextClick> ticket;
        if (remove) {
            require(targets.size()<blocks.next.size() || (nextClick && match(nextClick->screen)),
                    "ERR_ENGINE_NEXT_SELECT_ARROW");
        } else {
            require(canSelectNext(*preview),"ERR_ENGINE_NEXT_REQUIRE_FIELD");
            const auto tap=region.box(surface);
            require(allowedNext(*preview,tap),"ERR_ENGINE_NEXT_BLOCKED");
            Image blank;
            blank.width=surface.width; blank.height=surface.height;
            blank.rgb=frozen->pixels;
            ticket=NextClick{{region,surface.depth,cfg.mask,frozen->fp},frozen->owner,
                             frozen->clientId,patch(blank,tap.x,tap.y)};
            if (playbackForms()) {
                ticket->screen.tile=ticket->tile;
                targets.push_back(ticket->screen);
            }
        }
        poll();
        require(paused() && readBlocks(programDir,cfg.sizeScoped)==blocks,"ERR_ENGINE_RULES_CHANGED");
        if (updated!=blocks) saveBlocks(programDir,cfg.sizeScoped,updated);
        blocks=std::move(updated);
        if (!remove || (nextClick && match(nextClick->screen))) nextClick=std::move(ticket);
        if (!beforeText && playbackForms()) formEdited=true;
        st.reason=remove ? "INFO_ENGINE_NEXT_REMOVED" :
            beforeText && queuedCount() ? "INFO_ENGINE_NEXT_REFILL" :
            beforeText ? "INFO_ENGINE_NEXT_ONCE" :
            "INFO_ENGINE_NEXT_AFTER_TEXT";
        previewOutlines();
        preview.reset();
        event(remove ? "manual_clear" : "manual_next",-1,-1,"입력 후 클릭",0,
              remove ? "INFO_EVENT_REMOVED" : playbackForms() ? "INFO_EVENT_SCREEN" : "INFO_EVENT_ONCE");
        publish(true);
        return {{},{},st.reason,true};
    }

    PauseResult savePreview(const PauseEdit& edit) {
        require(preview.has_value(),"ERR_ENGINE_PREVIEW_REOPEN");
        const auto& area=edit.area;
        const auto& surface=preview->surface;
        require(area.kind=="tap" && area.left>=0 && area.top>=surface.height*cfg.mask/100 &&
                area.left<=area.x && area.x<area.right && area.right<=surface.width &&
                area.top<=area.y && area.y<area.bottom && area.bottom<=surface.height,
                "ERR_ENGINE_AREA_OUTSIDE");
        // Check for a deleted or replaced profile before modifying its rules.
        require(!fs::is_symlink(programDir.parent_path()) && !fs::is_symlink(programDir) &&
                !fs::is_symlink(st.folder) && !fs::is_symlink(st.folder/"events.jsonl") &&
                fs::is_regular_file(st.folder/"events.jsonl"),"ERR_ENGINE_RUN_PATH");
        auto updated=readBlocks(programDir,cfg.sizeScoped);
        require(updated==blocks,"ERR_ENGINE_RULES_CHANGED");
        const auto region=ProgramBlock::from(surface,area);
        const bool all=edit.op==PauseEdit::Op::All;
        const bool clear=edit.op==PauseEdit::Op::Clear;
        const bool keyboard=edit.op==PauseEdit::Op::Keyboard;
        if (edit.op==PauseEdit::Op::Next || (clear && edit.removeScope==BlockScope::Next))
            return saveNext(region,clear);
        // Match exactly the visible rectangle returned by boxesFor. A larger
        // overlapping area must never remove a smaller independent choice.
        const auto selected=[&](const ProgramBlock& b) {
            if (!b.applies(surface)) return false;
            const auto box=b.box(surface);
            return box.left==area.left && std::max(box.top,surface.height*cfg.mask/100)==area.top &&
                   box.right==area.right && box.bottom==area.bottom;
        };
        auto& program=updated.all;
        auto& local=updated.local;
        const auto onScreen=[&](const ScreenBlock& b) {
            // Use the unmodified table even after std::remove_if or the
            // subsequent move. Focus grouping depends on the other K areas.
            return blocks.visible(b,*preview,cfg.mask) && selected(b.area);
        };
        const auto localHere=[&](const ScreenBlock& b) {
            return selected(b.area) && (b.prohibits(*preview,cfg.mask) || blocks.visible(b,*preview,cfg.mask));
        };
        auto& fields=updated.keyboard;
        std::optional<Binding> armed;
        if (keyboard) {
            require(hooks.typeText && hooks.pauseAfterText && !cfg.observeOnly && frozen && frozen->clientId &&
                    position==0 && !pages.empty() && pages.front()<0,
                    "ERR_ENGINE_FIELD_NOT_CURRENT");
            require(playbackForms() || (edit.keyboard &&
                    KeyboardText::valid(edit.keyboard->value.data(),edit.keyboard->value.size())),
                    "ERR_ENGINE_TEXT_UNAVAILABLE");
            require(allowedField(*preview,area),"ERR_ENGINE_FIELD_EXCLUDED");
            for (const auto& field:fields) if (updated.visible(field,*preview,cfg.mask) && !selected(field.area)) {
                const auto& r=field.area;
                require(area.left>=r.right || area.right<=r.left || area.top>=r.bottom || area.bottom<=r.top,
                        "ERR_ENGINE_FIELD_EXISTS");
            }
            Image frame;
            frame.width=surface.width; frame.height=surface.height;
            frame.rgb=frozen->pixels;
            auto tap=region.box(surface);
            require(allowedField(*preview,tap),"ERR_ENGINE_FIELD_CENTER_BLOCKED");
            armed=Binding{{region,surface.depth,cfg.mask,frozen->fp},frozen->owner,frozen->clientId,
                          patch(frame,tap.x,tap.y),edit.keyboard};
        }
        // K and 1 are screen-local, A is scaled to the current program. A
        // different profile or scaling can place two rules at the same bounds.
        // Remove only the marker picked by the operator, never all layers.
        auto removeScope=edit.removeScope;
        if (clear && removeScope==BlockScope::None) {
            const bool k=std::any_of(fields.begin(),fields.end(),onScreen);
            const bool global=std::any_of(program.begin(),program.end(),selected);
            bool screen=std::any_of(local.begin(),local.end(),localHere);
            for (const auto& row:outcomes) if (row.surface==surface && matches(row.fp,preview->fp))
                for (const auto& entry:row.taps)
                    if (entry.second=="user_blocked" && selected(ProgramBlock::from(surface,entry.first)))
                        screen=true;
            require(int(k)+int(global)+int(screen)==1,"ERR_ENGINE_RULE_AMBIGUOUS");
            removeScope=k ? BlockScope::Keyboard : global ? BlockScope::Program : BlockScope::Screen;
        }
        const bool removeK=clear && removeScope==BlockScope::Keyboard;
        const bool removeScreen=clear && removeScope==BlockScope::Screen;
        const bool removeProgram=clear && removeScope==BlockScope::Program;
        if (!clear || removeK)
            fields.erase(std::remove_if(fields.begin(),fields.end(),onScreen),fields.end());
        if (keyboard) {
            fields.push_back(armed->screen);
        } else if (all) {
            if (std::none_of(program.begin(),program.end(),selected)) program.push_back(region);
        } else if (!clear || removeProgram)
            program.erase(std::remove_if(program.begin(),program.end(),selected),program.end());
        if (all || removeScreen) local.erase(std::remove_if(local.begin(),local.end(),localHere),local.end());
        auto records=outcomes;
        bool legacy=false;
        for (auto& row : records) {
            if (!(row.surface==surface) || !matches(row.fp,preview->fp)) continue;
            auto& taps=row.taps;
            taps.erase(std::remove_if(taps.begin(),taps.end(),[&](const auto& entry) {
                if (entry.second!="user_blocked" || !selected(ProgramBlock::from(surface,entry.first))) return false;
                legacy=true;
                return all || removeScreen;
            }),taps.end());
        }
        if (!keyboard && !all && !clear && !legacy && std::none_of(local.begin(),local.end(),localHere))
            local.push_back({region,surface.depth,cfg.mask,preview->fp});
        const bool removeOld=legacy && (all || removeScreen);
        require(!clear || removeOld || updated!=blocks,"ERR_ENGINE_RULE_NOT_FOUND");
        poll();
        require(paused(),"ERR_ENGINE_SAVE_REQUIRES_PAUSE");
        const bool removeGlobal=program.size()<blocks.all.size();
        if (removeGlobal || removeOld || local.size()<blocks.local.size()) separateLegacyRules(removeGlobal);
        Json db;
        if (removeOld) {
            db=readCache();
            Session prior(cfg,hooks);
            prior.root={integer(identity.at("width")),integer(identity.at("height"))};
            prior.readOutcomes(db);
            require(savedOutcomes(prior.outcomes)==savedOutcomes(outcomes),
                    "ERR_ENGINE_OUTCOMES_CHANGED");
            records.erase(std::remove_if(records.begin(),records.end(),
                [](const ScreenOutcomes& row){return row.taps.empty();}),records.end());
            if (records.empty()) db.erase("outcomes");
            else db["outcomes"]=savedOutcomes(records);
        }
        poll();
        require(paused() && readBlocks(programDir,cfg.sizeScoped)==blocks,"ERR_ENGINE_RULES_CHANGED");
        if (updated!=blocks) saveBlocks(programDir,cfg.sizeScoped,updated);
        if (removeOld) {
            // Store the new protection first on promotion. On a failed
            // second write keep the active graph in sync with the old rules.
            try { writeFile(cacheFile,dump(db)); }
            catch (...) {
                if (updated!=blocks) saveBlocks(programDir,cfg.sizeScoped,blocks);
                throw;
            }
            outcomes=std::move(records);
        }
        blocks=std::move(updated);
        // A field edit or conflicting exclusion invalidates the old intent.
        // Independent exclusions do not cancel the next click.
        const bool hadNext=nextClick.has_value();
        const auto removed=[&](const ScreenBlock& b) {
            if (clear) return removeK && selected(b.area) && blocks.visible(b,*preview,cfg.mask);
            if (onScreen(b)) return true;
            const auto& r=b.area;
            const Surface s{r.width,r.height,r.popup,b.depth};
            const auto tap=r.box(s);
            return programBlocked(blocks,s,tap) ||
                (!keyboard && b.applies(*preview,cfg.mask) && region.hits(s,tap));
        };
        bindings.erase(std::remove_if(bindings.begin(),bindings.end(),
            [&](const Binding& b){return removed(b.screen);}),bindings.end());
        answers.erase(std::remove_if(answers.begin(),answers.end(),
            [&](const auto& entry){return removed(entry.rule);}),answers.end());
        if (playbackForms() && (armed || removeK)) formEdited=true;
        if (armed && !playbackForms()) {
            bindings.push_back(std::move(*armed));
            queueForm(bindings.back());
        }
        int source=-1;
        const bool overlayChanged=!keyboard && !removeK;
        for (int i=0; i<int(nodes.size()); ++i) {
            auto& node=nodes[i];
            if (overlayChanged) applyOutcomes(node,false);
            if (node.surface==surface && node.fp==preview->fp) source=i;
        }
        if (overlayChanged) {
            applyOutcomes(*preview,false);
            stats();
        }
        if (nextClick && (keyboard || removeK || !canSelectNext(*preview) ||
            !allowedNext(*preview,nextClick->screen.area.box(surface)))) nextClick.reset();
        const auto scope=clear ? "사용자영역 제거" : keyboard ? "텍스트입력" : all ? "모든 화면" : "현재 화면";
        if (clear) {
            const auto kind=removeK ? "K" : removeScreen ? "1" : "A";
            st.reason=statusMessage("INFO_ENGINE_RULE_REMOVED",kind);
            const auto remaining=boxesFor(&*preview);
            for (const auto& b:remaining)
                if (b.risk=="block" && b.scope==BlockScope::None &&
                    b.left<=area.x && area.x<b.right && b.top<=area.y && area.y<b.bottom) {
                    st.reason=statusMessage("INFO_ENGINE_RULE_AUTO_KEPT",kind);
                    break;
                }
        } else if (keyboard && playbackForms()) {
            st.reason="INFO_ENGINE_FIELD_SAVED";
        } else if (keyboard) {
            st.reason=statusMessage(beforeText ? "INFO_ENGINE_FIELDS_CLEAR" :
                !canSelectNext(*preview) ? "INFO_ENGINE_FIELDS_REMAIN" : "INFO_ENGINE_FIELDS_MORE",
                std::to_string(queuedCount()));
        } else st.reason=all ? "INFO_ENGINE_BLOCK_ALL" : "INFO_ENGINE_BLOCK_CURRENT";
        if (hadNext && !nextClick && !playbackForms())
            st.reason=statusJoin(st.reason,"INFO_ENGINE_RESELECT_NEXT");
        previewOutlines();
        preview.reset();
        event(clear ? "manual_clear" : keyboard ? "manual_keyboard" : "manual_block",source,-1,scope,0,
              "("+std::to_string(region.left)+", "+std::to_string(region.top)+") – ("+
              std::to_string(region.right)+", "+std::to_string(region.bottom)+")");
        publish(true);
        return {{},{},st.reason,true};
    }

    void editWhilePaused() {
        if (!cfg.systemMouse || !hooks.pauseRequest || !hooks.pauseResult) return;
        const auto edit=hooks.pauseRequest();
        using Op=PauseEdit::Op;
        if (edit.op==Op::None) return;
        if (edit.op==Op::Cancel) { preview.reset(); return; }
        PauseResult result;
        try {
            if (edit.op==Op::Open || edit.op==Op::Older || edit.op==Op::Newer ||
                edit.op==Op::Latest || edit.op==Op::Popup) result=openPreview(edit.op);
            else if (edit.op==Op::All || edit.op==Op::Screen || edit.op==Op::Clear ||
                     edit.op==Op::Keyboard || edit.op==Op::Next) result=savePreview(edit);
            else result.message="ERR_ENGINE_RULE_TYPE";
        } catch (const fs::filesystem_error&) {
            result.message="ERR_ENGINE_RULE_ACCESS";
        } catch (const std::exception& e) {
            poll();
            result.message=safeStatus(e.what(),"ERR_ENGINE_RULE_EDIT");
        }
        hooks.pauseResult(std::move(result));
    }

    void wait(int ms = 0) {
        auto end = Clock::now() + std::chrono::milliseconds(ms);
        for (;;) {
            poll();
            if (paused()) {
                pausedAt = Clock::now();
                st.phase = "paused";
                publish(true);
                do {
                    editWhilePaused();
                    std::this_thread::sleep_for(20ms);
                    poll();
                    publish();
                } while (paused());
                preview.reset();
                // The popup may have been visible only during the pause capture.
                // A duplicate of the frozen frame was omitted from pages above.
                if (!beforeText && frozen && frozen->owner==root && pages.size()>history.size())
                    addHistory(std::move(*frozen));
                frozen.reset();
                pages.clear();
                position=0;
                pausedTime += Clock::now()-*pausedAt;
                pausedAt.reset();
                st.phase = "running";
                publish(true);
                const bool edited=std::exchange(formEdited,false);
                if (edited && playbackForms() && beforeText) {
                    Image blank;
                    blank.width=beforeText->surface.width;blank.height=beforeText->surface.height;
                    blank.rgb=beforeText->pixels;blank.clientId=beforeText->clientId;
                    active=beforeText->surface;
                    if (!handleSaved(blank,beforeText->fp,true)) resumeKeyboard();
                    if (paused()) continue;
                } else if (beforeText || queuedCount()) {
                    resumeKeyboard();
                    if (paused()) continue;
                } else if (edited && playbackForms()) replanAfterText=true;
            }
            publish();
            if (Clock::now() >= end) return;
            std::this_thread::sleep_until(std::min(end, Clock::now()+20ms));
        }
    }

    // Preserve machine-readable fields in the run log. The HTML is static
    // and uses the widget's display snapshot, including after a review edit.
    void recordStatus(Json& row,const std::string& name,const std::string& value) const {
        const auto code=statusCode(value);
        if (!isStatusCode(code)) { row[name]=clean(value); return; }
        const auto store=[&](const std::string& key,const std::string& v) {
            row[key]=statusCode(v);
            for (unsigned i=1;i<=2;++i) {
                const auto arg=statusArg(v,i);
                if (arg.empty()) break;
                row[key+"Args"].push_back(arg);
            }
        };
        store(name,value);
        const auto more=statusNotice(value);
        if (!more.empty()) store(name+"Notice",more);
        if (!cfg.reportMessages.parts.empty()) row[name+"Text"]=cfg.reportMessages.display(value);
    }

    void event(const std::string& status, int src = -1, int dst = -1,
               const std::string& label = "", int ms = 0, const std::string& detail = "") {
        Json e = {{"at",std::round(elapsed()*1000)/1000},{"src",src < 0 ? "" : number(src)},
                  {"dst",dst < 0 ? "" : number(dst)},{"label",clean(label)},{"ms",ms},
                  {"speed",st.speed},{"status",status}};
        recordStatus(e,"detail",detail);
        if (hooks.diagnostics) {
            const auto& d=*hooks.diagnostics;
            if (status=="capture" || status=="uniform_frame" || status=="error") e["capture"]=captureTrace();
            if (status=="input") {
                e["targetPid"]=std::to_string(d.targetPid);
                e["surfaceHwnd"]=std::to_string(d.surface);
                e["inputHwnd"]=std::to_string(d.lastInput);
                e["virtualMouse"]=d.virtualMouse;
            }
        }
        if (activeGoal>=0) e["scenarioId"]=goals[activeGoal].info.id;
        if (recent.size() >= 200) recent.pop_front();
        recent.push_back(e);
        if (log.is_open()) {
            log << dump(e) << '\n' << std::flush;
            require(bool(log), "ERR_ENGINE_EVENT_WRITE");
        }
    }

    bool accepts(const Surface& surface) const {
        return surface.popup ? cfg.systemMouse && surface.valid() : surface == root;
    }

    void restoreWindow() {
        wait();
        try { hooks.restoreTarget(); }
        catch (...) { poll(); throw; }
        wait();
    }

    // bx261224 Windows can disable the owner before an owned dialog paints, and
    // destroy the dialog before enabling its owner. Retry reads only. Never infer
    // an exit from visibility, or retry a protected frame or a delivered gesture.
    // Older capture hooks used bracket prefixes. Only the code determines
    // whether a read may be retried, never its arguments or translated text.
    static std::string captureCode(const std::string& reason) {
        if (!reason.empty() && reason.front()=='[') {
            static const std::pair<const char*,const char*> legacy[]={
                {"[bounds]","ERR_CAPTURE_BOUNDS"}, {"[switch]","ERR_CAPTURE_SWITCH"},
                {"[target]","ERR_CAPTURE_TARGET"}, {"[visibility]","ERR_CAPTURE_VISIBILITY"},
                {"[hidden]","ERR_CAPTURE_HIDDEN"}, {"[covered]","ERR_CAPTURE_COVERED"},
                {"[overlay]","ERR_CAPTURE_OVERLAY"}, {"[uniform]","ERR_CAPTURE_UNIFORM"},
                {"[copy]","ERR_CAPTURE_COPY"}, {"[area]","ERR_CAPTURE_AREA"}
            };
            for (const auto& item:legacy)
                if (reason.rfind(item.first,0)==0) return item.second;
        }
        const auto code=statusCode(reason);
        return code.rfind("ERR_CAPTURE_SWITCH_",0)==0 ? "ERR_CAPTURE_SWITCH" : code;
    }

    static bool visibleTransition(const std::string& code) {
        return code=="ERR_CAPTURE_SWITCH" || code=="ERR_CAPTURE_COVERED" || code=="ERR_CAPTURE_OVERLAY";
    }

    static bool transientRead(const std::string& code) {
        return visibleTransition(code) || code=="ERR_CAPTURE_BOUNDS" || code=="ERR_CAPTURE_TARGET" ||
               code=="ERR_CAPTURE_VISIBILITY" || code=="ERR_CAPTURE_HIDDEN" ||
               code=="ERR_CAPTURE_UNIFORM" || code=="ERR_CAPTURE_COPY";
    }

    Image capture(bool afterTap = false) {
        wait();
        const double startedAt=elapsed();
        bool retrying=false, restoredHere=false;
        for (;;) {
            try {
                auto im=hooks.capture();
                validateFrame(im);
                if (!protectInputs(im,active)) {
                    holdKeyboard("ERR_ENGINE_FIELD_CLEAR");
                    wait();
                    continue;
                }
                if (hooks.diagnostics) {
                    const auto& d=*hooks.diagnostics;
                    if (lastSurface!=d.surface || lastMethod!=d.method) {
                        lastSurface=d.surface;
                        lastMethod=d.method;
                        event("capture",-1,-1,d.method,0,"HWND "+std::to_string(d.surface)+" · "+
                              std::to_string(im.width)+" × "+std::to_string(im.height)+" px");
                    }
                }
                return im;
            } catch (const std::exception& ex) {
                const auto code=captureCode(ex.what());
                if (code=="ERR_CAPTURE_UNIFORM") saveUniform();
                poll();
                if (cfg.systemMouse && hooks.targetClosed && hooks.targetClosed()) throw;
                // The caller must record an actual minimizing click before restoring.
                if (!afterTap && !restoredHere && hooks.restoreTarget && hooks.targetMinimized &&
                        hooks.targetMinimized()) {
                    restoreWindow();
                    restoredHere=true;
                    event("app_restored", -1, -1, "", 0, "INFO_EVENT_RESTORING");
                    continue;
                }
                if (!cfg.systemMouse || cfg.observeOnly || !transientRead(code)) throw;
                // A verified surface behind an overlay or a changing owned popup
                // can safely wait for the session timeout. Bound unverifiable loss.
                if (!visibleTransition(code) && elapsed()-startedAt>=5.) throw;
                if (!retrying) {
                    retrying=true;
                    outlines();
                    st.reason="INFO_ENGINE_WINDOW_SWITCH";
                    event("switch_wait",-1,-1,"",0,safeStatus(ex.what(),code));
                    publish(true);
                }
            }
            wait(120);
        }
    }

    void validateFrame(const Image& im) {
        if (cfg.sizeScoped && im.popup)
            require(im.rootWidth>0 && im.rootHeight>0,"ERR_ENGINE_TARGET_CHANGED");
        const Surface owner{im.rootWidth ? im.rootWidth : im.width, im.rootHeight ? im.rootHeight : im.height};
        if (cfg.systemMouse && im.popup && (im.width<64 || im.height<64))
            throw std::runtime_error("ERR_CAPTURE_SWITCH_POPUP");
        if (!root.width) root = owner;
        active = {im.width, im.height, im.popup, im.popup ? std::max(1,im.popupDepth) : 0};
        require(owner.valid() && root == owner && accepts(active), "ERR_ENGINE_TARGET_CHANGED");
        require(im.rgb.size() == std::size_t(im.width)*im.height*3, "ERR_ENGINE_RGB_SIZE");
        const int masked = im.height * cfg.mask / 100;
        // The adapter must blank the same rows in both RGB and any encoded PNG.
        const auto offset = std::size_t(masked)*im.width*3;
        if (offset && std::any_of(im.rgb.begin(), im.rgb.begin()+offset, [](unsigned char c){ return c != 0; }))
            throw std::runtime_error("ERR_ENGINE_MASK_MISMATCH");
        for (std::size_t i = offset+3; i < im.rgb.size(); i += 3) {
            for (int c = 0; c < 3; ++c)
                if (std::abs(im.rgb[i+c]-im.rgb[offset+c]) >= 3) return;
        }
        if (hooks.diagnostics && !hooks.diagnostics->uniformSeen) {
            hooks.diagnostics->uniformSeen=true;
            hooks.diagnostics->uniform=im;
        }
        throw std::runtime_error(cfg.systemMouse ? "ERR_CAPTURE_UNIFORM" : "ERR_ENGINE_BLANK_CAPTURE");
    }

    // Only a recognized client may keep its map. A same-sized page can change
    // without changing HWND, so check the content as well as the popup depth.
    void showRecognized(const Bytes& fp) {
        if (!cfg.systemMouse || !hooks.outline || nodes.empty()) return;
        if (marked && marked->surface == active && matches(fp, marked->fp)) {
            // The host may have temporarily lost geometry while the screen stayed unchanged.
            outlines(marked);
            return;
        }
        const int found = locate(fp);
        if (found >= 0 && nodes[found].ready) outlines(&nodes[found]);
        else if (marked) outlines();
    }

    Image stable(Bytes& fp, const Bytes* old = nullptr, bool afterTap = false) {
        const auto origin = active;
        auto im = capture(afterTap || pendingTap.has_value());
        fp = fingerprint(im);
        rememberFrame(im,fp);
        showRecognized(fp);
        auto deadline = Clock::now()-pausedTime+2s;
        bool settling=false;
        bool observing=pendingTap.has_value();
        for (;;) {
            wait(110);
            const auto previous = active;
            im = capture(afterTap || pendingTap.has_value());
            // A paused operator can add the arrow during wait(). Use the same
            // observation budget as any ordinary tap, including no change.
            if (!observing && pendingTap) {
                observing=true;
                deadline=Clock::now()-pausedTime+2s;
            }
            auto next = fingerprint(im);
            rememberFrame(im,next);
            showRecognized(next);
            const bool expired = Clock::now()-pausedTime >= deadline;
            const auto reference=pendingTap ? &*pendingTap : old;
            const auto& source=pendingTap ? visits.back().page.surface : origin;
            const bool changed=!reference || !(source==active) || !matches(*reference,next);
            if (previous == active && matches(fp, next) && (changed || expired)) {
                fp = std::move(next);
                for (auto& v:visits) v.away=!v.shown;
                if (pendingTap) {
                    pendingTap.reset();
                    if (changed) ++st.changes;
                    event("resume",-1,-1,"입력 후 클릭",0,changed?"INFO_EVENT_CHANGED":"INFO_EVENT_SAME");
                    if (cfg.maxInputs>0 && st.actions>=cfg.maxInputs) throw End{"done","DONE_ENGINE_INPUT_LIMIT"};
                }
                return im;
            }
            if (expired) {
                require(cfg.systemMouse && !cfg.observeOnly, "ERR_ENGINE_SCREEN_UNSTABLE");
                // A valid but animating dialog is still inside the tracked client.
                // Continue polling under the normal session deadline, without input.
                if (!settling) {
                    settling=true;
                    st.reason="INFO_ENGINE_SCREEN_WAIT";
                    event("switch_wait",-1,-1,"",0,st.reason);
                    publish(true);
                }
                deadline=Clock::now()-pausedTime+2s;
            }
            fp = std::move(next);
        }
    }

    // The only input here is a verified, masked frame. Save at client resolution
    // once per visited screen, including replay and the final destination.
    void snapshot(int index, const Image& im, const Bytes& fp) {
        auto& n = nodes[index];
        if (n.captured || n.captureFailed) return;
        if (cfg.systemMouse) {
            n.minimizeBox = captionMinimize(im, im.height*cfg.mask/100, n.maximizeBox);
            if (n.ready && n.minimizeBox) {
                applyCaption(n);
                stats();
            }
        }
        Bytes png;
        if (!hooks.encodePng) {
            rememberFrame(im,fp,true);
            return;
        }
        const auto name = number(index) + ".png";
        try {
            png = hooks.encodePng(im);
            constexpr unsigned char sig[] = {137,80,78,71,13,10,26,10};
            require(png.size() >= 33 && std::equal(std::begin(sig), std::end(sig), png.begin()));
            writeFile(st.folder / name, reinterpret_cast<const char*>(png.data()), png.size());
            n.captured = true;
        } catch (...) {
            n.captureFailed = true;
            event("capture_failed", index, -1, name, 0, "ERR_ENGINE_CAPTURE_SAVE");
        }
        rememberFrame(im,fp,true,n.captured ? std::move(png) : Bytes{});
        if (n.captured && hooks.onSnapshot) hooks.onSnapshot();
    }

    std::optional<Candidate> checked(const Json& j, Surface surface, bool first, bool cached = false) const {
        const int width = surface.width, height = surface.height;
        const int masked = height * cfg.mask / 100;
        if (!j.is_object()) return {};
        for (auto name : {"kind","label","expected"})
            if (!j.contains(name) || !j.at(name).is_string()) return {};
        Candidate a;
        a.kind = j.at("kind");
        a.label = clean(j.at("label"));
        a.expected = clean(j.at("expected"));
        if (!cfg.systemMouse || cached) {
            if (!j.contains("risk") || !j.at("risk").is_string()) return {};
            a.risk = j.at("risk");
        }
        if (a.kind != "back" && a.kind != "tap" && a.kind != "swipe") return {};
        if (cfg.systemMouse && a.kind == "back") return {};
        if (a.kind != "back") {
            if (!j.contains("x") || !j.contains("y")) return {};
            a.x = integer(j.at("x")); a.y = integer(j.at("y"));
            a.x2 = a.x; a.y2 = a.y;
            if (a.kind == "swipe") {
                if (!j.contains("x2") || !j.contains("y2")) return {};
                a.x2 = integer(j.at("x2")); a.y2 = integer(j.at("y2"));
                if (a.x == a.x2 && a.y == a.y2) return {};
            }
            if (a.x < 0 || a.x >= width || a.x2 < 0 || a.x2 >= width ||
                a.y < masked || a.y >= height || a.y2 < masked || a.y2 >= height) return {};
            // Treat missing, malformed or inconsistent geometry as a point only.
            if (j.contains("left") && j.contains("top") && j.contains("right") && j.contains("bottom")) {
                const int l = integer(j.at("left")), t = integer(j.at("top"));
                const int r = integer(j.at("right")), b = integer(j.at("bottom"));
                if (l >= 0 && t >= masked && r <= width && b <= height &&
                    l <= std::min(a.x, a.x2) && std::max(a.x, a.x2) < r &&
                    t <= std::min(a.y, a.y2) && std::max(a.y, a.y2) < b) {
                    a.left = l; a.top = t; a.right = r; a.bottom = b;
                }
            }
        }
        if (cfg.systemMouse) {
            if (a.label.empty()) return {};
            if (!cached && j.contains("scenario") && j.at("scenario").is_string())
                a.scenario = clean(j.at("scenario"), 28);
            std::string role;
            if (cached) role = a.risk == "block" ? "exit" : a.risk == "dismiss" ? "dismiss" : "control";
            else if (j.contains("role")) {
                if (!j.at("role").is_string()) return {};
                role = j.at("role");
                if (role != "control" && role != "dismiss" && role != "exit" &&
                    role != "minimize" && role != "maximize") return {};
            }
            a.risk = desktopRole(a, role, width, height, surface.popup);
            if (cached) {
                if (j.contains("minimize")) {
                    require(j.at("minimize") == true && a.kind == "tap" && a.risk == "block");
                    a.minimize = true;
                }
                if (j.contains("maximize")) {
                    require(j.at("maximize") == true && !a.minimize && !surface.popup && a.kind == "tap" && a.risk == "block");
                    a.maximize = true;
                }
            } else if (role == "minimize") {
                if (a.kind != "tap") return {};
                a.exclude(true);
            } else if (minimizeCommand(a,surface.popup)) a.exclude(true);
            else if ((!surface.popup && role == "maximize" && a.kind == "tap") || maximizeCommand(a,surface.popup))
                a.exclude(false, true);
            return a;
        }
        const std::string text = j.at("label").get<std::string>() + " " + j.at("expected").get<std::string>();
        if (a.label.empty() || text.size() > 960 || (a.risk != "safe" && a.risk != "confirm")
            || risky(text) || (first && a.kind == "back")) a.risk = "block";
        return a;
    }

    std::vector<Outline> boxesFor(const Node* node) const {
        std::vector<Outline> boxes;
        if (node) {
            const int width = node->surface.width, height = node->surface.height;
            const int masked = height * cfg.mask / 100;
            boxes.reserve(node->actions.size());
            const auto addBox = [&](const Action& a, const std::string& risk, bool disabled, bool minimize, bool maximize) {
                if (a.kind == "back") return;
                if (a.right > a.left && a.bottom > a.top)
                    boxes.push_back({a.left, a.top, a.right, a.bottom, risk, disabled, false, minimize, maximize});
                else
                    boxes.push_back({std::max(0, a.x-10), std::max(masked, a.y-10),
                                     std::min(width, a.x+10), std::min(height, a.y+10),
                                     risk, disabled, true, minimize, maximize});
            };
            // Return the exact visible part of the saved rectangle. Clicking
            // it again must edit the same rule, even after scaling or reanalysis.
            const auto rule = [&](const Action& a, BlockScope scope) {
                const int top=std::max(masked,a.top);
                if (top>=a.bottom) return;
                for (auto& box : boxes) {
                    if (box.scope==BlockScope::None || box.left!=a.left || box.top!=top ||
                        box.right!=a.right || box.bottom!=a.bottom) continue;
                    if (scope==BlockScope::Program) box.scope=scope;
                    return;
                }
                boxes.push_back({a.left,top,a.right,a.bottom,"block",false,false,false,false,scope});
            };
            for (const auto& a : node->actions) {
                if (a.scope!=BlockScope::None) rule(a.region,a.scope);
                else if (!a.covered || a.risk=="block") addBox(a,a.risk,a.disabled,a.minimize,a.maximize);
            }
            // A fresh analysis can omit an already learned control. Keep its warning
            // on the matching screen without inventing a new executable action.
            if (cfg.systemMouse) {
                const auto warning = [&](const Action& a, bool minimize, bool maximize) {
                    for (const auto& box : boxes)
                        if (box.risk == "block" && box.left <= a.x && a.x < box.right &&
                            box.top <= a.y && a.y < box.bottom) return;
                    for (const auto& candidate : node->actions)
                        if (candidate.risk == "block" && sameRecordedInput(candidate,a)) return;
                    addBox(a, "block", false, minimize, maximize);
                };
                for (const auto& row : outcomes) {
                    if (!(node->surface == row.surface) || !matches(node->fp, row.fp)) continue;
                    for (const auto& [tap,result] : row.taps) {
                        if (result=="user_blocked")
                            rule(ProgramBlock::from(node->surface,tap).box(node->surface),BlockScope::Screen);
                        else if (result=="app_closed" || result=="app_minimized" || result=="app_maximized")
                            warning(tap,result=="app_minimized",result=="app_maximized");
                    }
                }
                for (const auto& b : blocks.local) if (b.prohibits(*node,cfg.mask))
                    rule(b.area.box(node->surface),BlockScope::Screen);
                for (const auto& b : blocks.all) if (b.applies(node->surface))
                    rule(b.box(node->surface),BlockScope::Program);
                for (const auto& b : blocks.keyboard) if (blocks.visible(b,*node,cfg.mask)) {
                    const auto& a=b.area;
                    boxes.push_back({a.left,a.top,a.right,a.bottom,"keyboard",false,false,
                                     false,false,BlockScope::Keyboard});
                }
                for (const auto& b:blocks.next) if (blocks.visible(b,*node,cfg.mask)) {
                    const auto& a=b.area;
                    boxes.push_back({a.left,a.top,a.right,a.bottom,"next",false,false,
                                     false,false,BlockScope::Next});
                }
                if (blocks.next.empty() && nextClick && nextClick->screen.applies(*node,cfg.mask)) {
                    const auto& a=nextClick->screen.area;
                    boxes.push_back({a.left,a.top,a.right,a.bottom,"next",false,false,
                                     false,false,BlockScope::Next});
                }
                if (node->minimizeBox) warning(*node->minimizeBox, true, false);
                if (node->maximizeBox) warning(*node->maximizeBox, false, true);
            }
        }
        return boxes;
    }

    const Node* marked = nullptr;
    void outlines(const Node* node = nullptr) {
        if (!hooks.outline) return;
        marked = node;
        hooks.outline(boxesFor(node));
    }

    void stats() {
        st.screens = static_cast<int>(nodes.size());
        st.buttons = st.transitions = st.blocked = 0;
        for (const auto& n : nodes) for (const auto& a : n.actions) {
            ++st.buttons;
            if (!a.eligible()) ++st.blocked;
            st.transitions += static_cast<int>(a.history.size());
            if (a.dst >= 0 && !a.history.count(a.dst)) ++st.transitions;
        }
    }

    Json graph(bool cache) const {
        Json screens = Json::array(), edges = Json::array();
        int i = 0;
        for (const auto& node : nodes) {
            Json n = {{"id",number(i)},{"label",node.label},{"ready",node.ready},
                      {"width",node.surface.width},{"height",node.surface.height},
                      {"popup",node.surface.popup},{"actions",Json::array()}};
            if (node.surface.depth > 1) n["depth"] = node.surface.depth;
            if (!cache) n["screenKey"] = flowScreenKey(node.fp);
            if (cache) n["fp"] = hex(node.fp);
            else if (node.captured) {
                n["capture"] = number(i) + ".png";
                if (!cfg.systemMouse) n["controlMap"] = true;
            }
            else if (node.captureFailed) n["captureFailed"] = true;
            for (const auto& a : node.actions) {
                if (cache && a.backdrop) n["backdropIndex"]=n["actions"].size();
                n["actions"].push_back(a.serialize(cache));
                if (!cache) {
                    const auto edge = [&](int dst, int count, int total, bool current) {
                        edges.push_back({{"src",number(i)},{"dst",number(dst)},{"label",a.label},
                                         {"button",n["actions"].size()},
                                         {"count",count},{"total",total},{"disabled",a.disabled || !current || a.scope!=BlockScope::None}});
                        if (current && a.outcome == "popup_closed") edges.back()["outcome"] = a.outcome;
                    };
                    for (const auto& previous : a.history)
                        if (previous.first != a.dst)
                            edge(previous.first, previous.second.first, previous.second.second, false);
                    if (a.dst >= 0) {
                        const auto prior = a.history.find(a.dst);
                        const auto counts = prior == a.history.end() ? std::pair<int,int>{} : prior->second;
                        edge(a.dst, a.observed + counts.first, a.lifetime + counts.second, true);
                    }
                }
            }
            // Legacy v4 readers check each action byte-for-byte, but accept optional node metadata.
            if (cache && cfg.systemMouse && std::any_of(node.actions.begin(),node.actions.end(),
                    [](const Candidate& a) { return !a.scenario.empty(); })) {
                auto& titles=n["scenarioTitles"];
                for (const auto& a : node.actions) titles.push_back(a.scenario);
            }
            screens.push_back(std::move(n));
            ++i;
        }
        Json out = {{"version",Version},{"speed",st.speed}};
        out["nodes"] = std::move(screens);
        if (cache) {
            out["identity"] = identity;
            if (cfg.systemMouse) out["manualOverlay"] = true;
        }
        else out["edges"] = std::move(edges);
        return out;
    }

    Surface storedSurface(const Json& row) const {
        const bool popup = row.value("popup",false);
        const int depth = row.contains("depth") ? integer(row.at("depth")) : (popup ? 1 : 0);
        const Surface surface{integer(row.at("width")), integer(row.at("height")), popup, depth};
        require(accepts(surface));
        return surface;
    }

    // Store only the source fingerprint and observed buttons in the existing flow cache.
    // Fresh exploration resets routes, but it must not forget a confirmed exit.
    void readOutcomes(const Json& db) {
        if (!cfg.systemMouse || !db.contains("outcomes")) return;
        const auto& screens = db.at("outcomes");
        require(screens.is_array());
        for (const auto& s : screens) {
            const auto& taps = s.at("taps");
            require(taps.is_array() && !taps.empty() && taps.size() <= MaxActions*2);
            ScreenOutcomes row{storedSurface(s), unhex(s.at("fp"), MapW*MapH*3), {}};
            for (const auto& tap : taps) {
                const auto item = checked(tap, row.surface, false);
                const auto result = tap.at("outcome").get<std::string>();
                require(item && (result == "user_blocked" || (item->kind == "tap" &&
                        (result == "app_closed" || result == "app_minimized" ||
                        (result == "app_maximized" && !row.surface.popup) ||
                        (result == "popup_closed" && row.surface.popup)))));
                row.taps.emplace_back(*item, result);
            }
            outcomes.push_back(std::move(row));
        }
    }

    static Json savedOutcomes(const std::vector<ScreenOutcomes>& records) {
        auto screens = Json::array();
        for (const auto& row : records) {
            auto taps = Json::array();
            for (const auto& [a, result] : row.taps) {
                Json tap = {{"kind",a.kind},{"x",a.x},{"y",a.y},{"label",a.label},
                            {"expected",""},{"outcome",result}};
                if (a.kind == "swipe") tap.update({{"x2",a.x2},{"y2",a.y2}});
                writeBounds(tap, a);
                taps.push_back(std::move(tap));
            }
            screens.push_back({{"width",row.surface.width},{"height",row.surface.height},
                               {"popup",row.surface.popup},{"depth",row.surface.depth},
                               {"fp",hex(row.fp)},{"taps",std::move(taps)}});
        }
        return screens;
    }

    void applyCaption(Node& node) const {
        for (auto& a : node.actions) {
            if (a.kind != "tap" || !a.outcome.empty()) continue;
            const auto inside = [&](const std::optional<Action>& b) {
                return b && a.x >= b->left && a.x < b->right && a.y >= b->top && a.y < b->bottom;
            };
            if (inside(node.minimizeBox)) a.exclude(true);
            else if (inside(node.maximizeBox)) a.exclude(false,true);
        }
    }

    void applyOutcomes(Node& node,bool includeAutomatic=true) const {
        for (auto& a : node.actions) a.scope=BlockScope::None;
        const auto mark=[&](Candidate& a, const ProgramBlock& area, BlockScope scope) {
            a.scope=scope;
            a.region=area.box(node.surface);
        };
        for (const auto& row : outcomes) {
            if (!(node.surface == row.surface) || !matches(node.fp, row.fp)) continue;
            for (auto& a : node.actions) for (const auto& [tap, result] : row.taps) {
                if (!sameRecordedInput(a, tap)) continue;
                if (result=="user_blocked") {
                    mark(a,ProgramBlock::from(node.surface,tap),BlockScope::Screen);
                    continue;
                }
                // Edits only project manual scopes over an immutable base.
                // Reapplying exclude() would retire edges or reset flags.
                if (!includeAutomatic) continue;
                if (a.outcome=="app_closed" || (a.outcome=="app_minimized" && result=="popup_closed")) continue;
                a.outcome = result;
                if (result != "popup_closed") a.exclude(result == "app_minimized", result == "app_maximized");
            }
        }
        for (const auto& b : blocks.local) if (b.prohibits(node,cfg.mask))
            for (auto& a : node.actions) if (b.area.hits(node.surface,a))
                mark(a,b.area,BlockScope::Screen);
        for (const auto& b : blocks.all) if (b.applies(node.surface))
            for (auto& a : node.actions) if (b.hits(node.surface,a))
                mark(a,b,BlockScope::Program);
    }

    static bool addOutcome(std::vector<ScreenOutcomes>& records, const Node& node,
                           const Action& a, const std::string& result) {
        auto it = std::find_if(records.begin(), records.end(), [&](const auto& row) {
            return node.surface == row.surface && matches(node.fp, row.fp);
        });
        if (it == records.end()) {
            records.push_back({node.surface,node.fp,{}});
            it = records.end()-1;
        }
        auto& taps = it->taps;
        auto hit = std::find_if(taps.begin(), taps.end(), [&](const auto& item) {return sameRecordedInput(a,item.first);});
        if (hit != taps.end()) {
            if (hit->second == result || hit->second == "app_closed" || hit->second == "user_blocked") return false;
            if (hit->second != "popup_closed" && (result == "popup_closed" || result == "user_blocked")) return false;
            *hit = {a,result};
        } else {
            require(taps.size() < MaxActions*2, "ERR_ENGINE_ACTION_LIMIT");
            taps.emplace_back(a,result);
        }
        return true;
    }

    void remember(Node& node, const Candidate& a, const std::string& result) {
        if (!addOutcome(outcomes,node,a,result)) return;
        outcomesDirty = true;
        applyOutcomes(node);
    }

    Json readCache() const {
        auto db = readStored(cacheFile,cfg.systemMouse);
        require(db.at("version") == Version && db.at("identity") == identity);
        return db;
    }

    void save() {
        if (cfg.observeOnly || nodes.empty() || !nodes[0].ready) return;
        if (!outcomesDirty && (!dirty || cfg.mode == "replay")) return;
        // Playback may learn a new exclusion, but must preserve the original graph.
        auto db = cfg.mode == "replay" ? readCache() : graph(true);
        if (!outcomes.empty()) db["outcomes"] = savedOutcomes(outcomes);
        writeFile(cacheFile, dump(db));
        dirty = outcomesDirty = false;
    }

    // Used only after a failed run. The UI may answer after this Session is gone.
    void offerReview() {
        if (!delivered || !hooks.review || cancelled || (hooks.cancel && hooks.cancel())) return;
        const auto& [source,button] = *delivered;
        const auto& node = nodes.at(source);
        if (programBlocked(blocks,node.surface,button)) return;
        for (const auto& b : blocks.local)
            if (b.prohibits(node,cfg.mask) && b.area.hits(node.surface,button)) return;
        auto records = outcomes;
        if (!addOutcome(records,node,button,"user_blocked")) return;
        const auto file = fs::absolute(cacheFile), run = fs::absolute(st.folder);
        const auto folder = file.parent_path();
        if (run.parent_path()!=folder || fs::is_symlink(folder) || fs::is_symlink(run)) return;
        const auto original = std::make_shared<const Json>(readCache());
        const auto changes = std::make_shared<const Json>(savedOutcomes(records));
        Review review;
        review.button = button;
        review.frame = std::move(deliveredFrame);
        review.width = node.surface.width;
        review.height = node.surface.height;
        const auto image = run/(number(source)+".png");
        if (node.captured && !fs::is_symlink(image) && fs::is_regular_file(image) &&
            fs::canonical(image).parent_path()==fs::canonical(run)) review.capture = image;
        const auto region = ProgramBlock::from(node.surface,button);
        review.button.left=region.left; review.button.top=region.top;
        review.button.right=region.right; review.button.bottom=region.bottom;
        const auto previous = std::make_shared<const ProgramBlocks>(blocks);
        const auto commit = [file,run,original,changes,previous,region,sized=cfg.sizeScoped,screen=number(source),pressed=button](bool all) {
            try {
                // Never resurrect a deleted profile, update a different program or replace newer learning.
                if (fs::is_symlink(run.parent_path().parent_path()) || fs::is_symlink(run.parent_path()) ||
                    fs::is_symlink(run) || !fs::is_regular_file(run/"result.json")) return false;
                auto db = readStored(file,true);
                auto current = readBlocks(run.parent_path(),sized);
                if (db != *original || current != *previous) return false;
                if (all) {
                    if (std::find(current.all.begin(),current.all.end(),region)!=current.all.end()) return false;
                    current.all.push_back(region);
                    saveBlocks(run.parent_path(),sized,current);
                } else {
                    db["outcomes"] = *changes;
                    writeFile(file,dump(db));
                }
                // The exclusion is already durable. Reflect it in
                // this report too, without discarding the recorded transition history.
                try {
                    auto data = readStored(run/"result.json",true);
                    bool marked=false;
                    if (all) {
                        const int added = markProgramBlocks(data.at("nodes"),current);
                        data["blocked"]=integer(data.at("blocked"),0)+added;
                        for (auto& edge : data.at("edges")) for (const auto& row : data.at("nodes"))
                            if (row.at("id")==edge.at("src") &&
                                row.at("actions").at(integer(edge.at("button"))-1).value("outcome","")=="program_blocked")
                                edge["disabled"]=true;
                        marked=true;
                    } else for (auto& row : data.at("nodes")) if (row.at("id")==screen)
                        for (auto& a : row.at("actions")) {
                            if (a.at("kind")!=pressed.kind || a.at("x")!=pressed.x || a.at("y")!=pressed.y ||
                                a.at("x2")!=pressed.x2 || a.at("y2")!=pressed.y2) continue;
                            if (a.at("risk")!="block") data["blocked"]=integer(data.at("blocked"),0)+1;
                            a["risk"]="block";
                            a["outcome"]="user_blocked";
                            marked=true;
                            break;
                        }
                    if (marked) {
                        writeFile(run/"result.json",dump(data));
                        writeFile(run/"report.html",report(data));
                        refreshFlowMap(run.parent_path(),true,sized);
                    }
                } catch (...) {}
                return true;
            } catch (...) { return false; }
        };
        review.save = [commit] { return commit(false); };
        review.saveAll = [commit] { return commit(true); };
        hooks.review(std::move(review));
    }

    void identify() {
        const auto key = programKey(programName(cfg.key,cfg.systemMouse),cfg.systemMouse);
        identity = {{"version",Version},{"app",key},{"width",root.width},{"height",root.height},
                    {"mask",cfg.mask},{"sample",false}}; // Preserve the v4 cache key for real targets.
        if (cfg.systemMouse) {
            identity["input"] = "system-mouse";
            identity["explorer"] = "popup-v1";
        }
        cacheFile = programDir / (cfg.sizeScoped ? "flow.json" : cacheName(identity));
    }

    // K1QC 0.6.26 did not record the title. Never read a sibling EXE directory:
    // the operator explicitly assigns a copy to one Title_EXE before its first run.
    std::string copiedFrom() const {
        if (cfg.sizeScoped || !cfg.systemMouse || cfg.observeOnly || cfg.windowTitle.empty() ||
            cfg.key!=desktopLearningKey(cfg.app,cfg.windowTitle)) return {};
        const auto exe=programKey(programName(cfg.app,true),true);
        return exe==programKey(programName(cfg.key,true),true) ? std::string() : exe;
    }

    void importCopiedProfile() {
        const auto previous=copiedFrom();
        if (previous.empty() || fs::exists(cacheFile) || fs::is_symlink(cacheFile)) return;
        Json old=identity;
        old["app"]=previous;
        const auto source=programDir/cacheName(old);
        if (!fs::exists(source)) return;
        auto db=readStored(source,true);
        require(db.at("version")==Version && db.at("identity")==old &&
                db.at("nodes").is_array() && !db.at("nodes").empty() && db.at("speed").is_number(),
                "ERR_ENGINE_PROFILE_COPY_FORMAT");
        db["identity"]=identity;
        require(!fs::exists(cacheFile) && !fs::is_symlink(cacheFile));
        writeFile(cacheFile,dump(db));
        event("profile_copy",-1,-1,previous,0,"INFO_EVENT_PROFILE");
    }

    void restore() {
        identify();
        if (!cfg.sizeScoped && !st.folder.empty()) importCopiedProfile();
        outcomes.clear();
        if (cfg.mode == "learn" && !cfg.systemMouse) return;
        if (!fs::exists(cacheFile)) {
            // A legacy masked K/arrow is not a playable full-screen route.
            const auto forCapture=[&](const ScreenBlock& b){return b.mask==cfg.mask;};
            if (playbackForms() && cfg.scenarios.empty() &&
                (std::any_of(blocks.keyboard.begin(),blocks.keyboard.end(),forCapture) ||
                 std::any_of(blocks.next.begin(),blocks.next.end(),forCapture))) return;
            require(cfg.mode != "replay", cfg.systemMouse ?
                "ERR_ENGINE_PATH_MISSING" :
                "ERR_ENGINE_SIZE_PATH_MISSING");
            return;
        }
        if (cfg.mode == "learn") {
            // A broken legacy route file must still be recoverable with a fresh exploration.
            Json previous;
            try { previous = readCache(); }
            catch (const std::runtime_error&) { return; }
            catch (const Json::exception&) { return; }
            readOutcomes(previous);
            return;
        }
        const auto db = readCache();
        readOutcomes(db);
        const auto& rows = db.at("nodes");
        require(rows.is_array() && !rows.empty() && db.at("speed").is_number());
        std::deque<Node> loaded;
        std::map<std::string,int> byId;
        for (int i=0; i<int(rows.size()); ++i) byId.emplace(number(i),i);
        for (const auto& row : rows) {
            const auto i = static_cast<int>(loaded.size());
            const auto& actions = row.at("actions");
            Node node;
            require(!cfg.systemMouse || row.at("popup").is_boolean());
            node.surface = storedSurface(row);
            require(row.at("id") == number(i) && actions.is_array() && actions.size() <= MaxActions);
            node.fp = unhex(row.at("fp"), MapW*MapH*3);
            node.label = clean(row.at("label"));
            node.ready = row.at("ready").get<bool>();
            require(node.ready || (i && actions.empty()));
            int backdropIndex=-1;
            if (row.contains("backdropIndex")) {
                backdropIndex=integer(row.at("backdropIndex"));
                require(cfg.systemMouse && !node.surface.popup && backdropIndex>=0 &&
                        backdropIndex<int(actions.size()));
            }
            for (const auto& stored : actions) {
                auto item = checked(stored, node.surface, i == 0, true);
                require(item.has_value());
                auto& a = *item;
                a.startPatch = unhex(stored.at("patch"), TileW*TileH*3);
                if (a.kind == "swipe") a.endPatch = unhex(stored.at("endPatch"), TileW*TileH*3);
                a.disabled = stored.at("disabled").get<bool>();
                a.verify = cfg.systemMouse && stored.value("verify",false);
                a.total = integer(stored.at("total"));
                require(a.total >= 0 && a.total < MaxCount);
                if (stored.contains("dst")) {
                    const auto dst = byId.find(stored.at("dst").get_ref<const std::string&>());
                    require(dst != byId.end());
                    a.dst = dst->second;
                    a.lifetime = integer(stored.at("lifetime"));
                    require(a.dst >= 0 && a.dst != i && a.eligible()
                            && a.lifetime > 0 && a.lifetime <= a.total);
                }
                require(a.serialize(true) == stored);
                if (int(node.actions.size())==backdropIndex) {
                    require(a.kind=="tap" && (a.risk=="dismiss" || a.risk=="block"));
                    a.backdrop=true;
                }
                if (cfg.systemMouse && row.contains("scenarioTitles")) {
                    const auto& labels=row.at("scenarioTitles");
                    require(labels.is_array() && labels.size()==actions.size());
                    a.scenario=clean(labels.at(node.actions.size()),28);
                }
                // Apply the new rule after validating old v4 rows, including former replay edges.
                if (cfg.systemMouse && minimizeCommand(a,node.surface.popup)) a.exclude(true);
                else if (cfg.systemMouse && maximizeCommand(a,node.surface.popup)) a.exclude(false,true);
                // A previous unresponsive click must not hide a control in the next test.
                if (cfg.systemMouse && canLearn() && (!a.backdrop || !a.total)) a.disabled = false;
                for (const auto& prev : node.actions) require(!prev.same(a));
                node.actions.push_back(std::move(a));
            }
            applyOutcomes(node);
            // Older caches flattened a user choice into risk=block and lost
            // the original role. Never replay a guessed role. Request a fresh
            // classification after removal if no prior delivered input exists.
            if (cfg.systemMouse && !db.value("manualOverlay",false)) for (auto& a : node.actions) {
                if (a.scope==BlockScope::None || a.risk!="block" || a.minimize || a.maximize ||
                    !a.outcome.empty()) continue;
                a.risk=desktopRole(a,"control",node.surface.width,node.surface.height,node.surface.popup);
                if (a.risk!="block") a.verify=(a.total==0);
            }
            loaded.push_back(std::move(node));
        }
        marked = nullptr;
        nodes = std::move(loaded);
        stats();
        restored = st.screens;
        savedSpeed = clampSpeed(db.at("speed").get<double>());
    }

    int locate(const Bytes& fp) const {
        for (int i = 0; i < static_cast<int>(nodes.size()); ++i)
            if (nodes[i].surface == active && matches(fp, nodes[i].fp)) return i;
        return -1;
    }

    int add(const Bytes& fp) {
        nodes.emplace_back();
        nodes.back().surface = active;
        nodes.back().fp = fp;
        stats();
        return st.screens-1;
    }

    bool canLearn() const { return (cfg.observeOnly || cfg.mode != "replay") && bool(hooks.analyze); }

    // Called before holding any action pointer. A restored v4 node may already
    // be marked ready even though the older explorer found no way out of it.
    void checkBackdrop(Node& node,const Image& im) {
        if (!cfg.systemMouse || cfg.observeOnly || im.popup) return;
        node.backdropChecked=true;
        // Reapply visibility on replay as well. QA only uses saved transitions
        // and keeps Goal pointers into the original action vector.
        for (auto& a:node.actions) a.covered=false;
        const auto panel=inlinePanel(im,im.height*cfg.mask/100);
        if (!panel) {
            for (auto& a:node.actions) if (a.backdrop) a.covered=true;
            return;
        }
        bool recorded=false,dismiss=false;
        for (auto& a:node.actions) {
            if (a.backdrop) {recorded=true;continue;}
            a.covered=!panel->contains(a.x,a.y) || !panel->contains(a.x2,a.y2);
            if (a.risk=="dismiss" && !a.covered && !a.disabled) dismiss=true;
        }
        if (!canLearn() || recorded || dismiss || node.actions.size()>=MaxActions) return;
        // Choose exactly one site. Manual blocks are applied to that site
        // below, never worked around by walking the dimmer to another point.
        for (int percent:{50,40,60,30,70}) for (int side:{1,0}) {
            const int x=side?(panel->right+im.width)/2:panel->left/2;
            const int y=panel->top+(panel->bottom-panel->top)*percent/100;
            if (!clearBackdrop(im,*panel,node,x,y)) continue;
            const int radius=std::clamp(std::min(im.width,im.height)/40,10,20);
            Candidate a;
            static_cast<Action&>(a)={"팝업 바깥 누르기","tap","dismiss","팝업 닫힘",
                x,y,x,y,x-radius,y-radius,x+radius+1,y+radius+1};
            a.backdrop=true;
            a.scenario="어두운 배경을 눌러 팝업 닫기";
            a.startPatch=patch(im,x,y);
            node.actions.push_back(std::move(a));
            applyOutcomes(node);
            dirty=true;
            return;
        }
    }

    bool verifyBackdrop(const Node& node,const Candidate& a,const Image& im) const {
        if (!a.backdrop) return true;
        const auto panel=inlinePanel(im,im.height*cfg.mask/100);
        return panel && clearBackdrop(im,*panel,node,a.x,a.y);
    }

    void learn(int index, const Image& im, bool again = false) {
        require(canLearn(), "ERR_ENGINE_SCREEN_MISMATCH");
        // Fresh report images have already signalled this capture.
        if ((again || !nodes[index].captured) && hooks.onSnapshot) hooks.onSnapshot();
        st.reason = statusMessage(again ? "INFO_ENGINE_REANALYZE" : "INFO_ENGINE_ANALYZE",number(index));
        ++st.calls;
        publish(true);
        std::string response;
        try {
            const auto& analyze = again && hooks.recheck ? hooks.recheck : hooks.analyze;
            response = analyze(im, [this] {
                if (stop()) return true;
                if (paused()) wait();
                st.phase = "running";
                publish();
                return false;
            });
        } catch (...) {
            poll();
            throw;
        }
        st.phase = "running";
        wait();
        require(response.size() <= 65536, "ERR_ENGINE_ANALYSIS_SIZE");
        const auto r = parse(response);
        const auto& actions = r.at("actions");
        require(r.at("screen").is_string() && actions.is_array() && actions.size() <= (cfg.systemMouse ? 64u : 32u),
                "ERR_ENGINE_ANALYSIS_FORMAT");
        Node& node = nodes[index];
        node.label = clean(r.at("screen"));
        const auto append = [&](Candidate a) {
            auto& list = node.actions;
            auto dupe = std::find_if(list.begin(), list.end(), [&](const Candidate& b) {
                if (a.same(b)) return true;
                return cfg.systemMouse && sameTap(a, b);
            });
            if (dupe != list.end()) {
                if (dupe->backdrop) {
                    // A later analysis found a real control here. Do not retry
                    // this site as blank background.
                    dupe->disabled=true;
                    return;
                }
                if (!a.scenario.empty()) dupe->scenario = a.scenario;
                if (!cfg.systemMouse) {
                    if (a.risk != "safe") dupe->risk = "block";
                } else if (dupe->verify) {
                    // Restore a legacy control only with a current classification.
                    dupe->verify=false;
                    dupe->risk=a.risk;
                    if (!a.eligible()) dupe->exclude(a.minimize,a.maximize);
                } else if (!a.eligible()) {
                    dupe->exclude(dupe->minimize || a.minimize, dupe->maximize || a.maximize);
                } else if (dupe->eligible()) {
                    if (a.risk == "dismiss") dupe->risk = "dismiss";
                    if (again && dupe->disabled) {
                        // Keep the old count, but refresh a stale hit point only after re-detection.
                        const auto fresh = patch(im, a.x, a.y);
                        if (!matches(dupe->startPatch, fresh, true)) {
                            static_cast<Action&>(*dupe) = a;
                            dupe->startPatch = fresh;
                            if (a.kind == "swipe") dupe->endPatch = patch(im, a.x2, a.y2);
                            dupe->disabled = false;
                        }
                    }
                }
                return;
            }
            if (list.size() >= MaxActions) return;
            a.startPatch = patch(im, a.x, a.y);
            if (a.kind == "swipe") a.endPatch = patch(im, a.x2, a.y2);
            list.push_back(std::move(a));
        };
        if (cfg.systemMouse) {
            for (auto& hit : panelCloses(im, im.height * cfg.mask / 100)) {
                Candidate a;
                static_cast<Action&>(a) = std::move(hit);
                a.risk = desktopRole(a, "dismiss", im.width, im.height, im.popup);
                append(std::move(a));
            }
        }
        for (const auto& raw : actions) {
            auto candidate = checked(raw, node.surface, !index);
            if (candidate) append(std::move(*candidate));
        }
        if (cfg.systemMouse) {
            applyCaption(node);
            applyOutcomes(node);
            checkBackdrop(node,im);
            std::stable_partition(node.actions.begin(), node.actions.end(),
                                  [](const Candidate& a) {return a.risk == "dismiss";});
            node.rechecked = again;
        }
        node.ready = true;
        outlines(&node);
        dirty = true;
        stats();
        std::string detail=statusMessage("INFO_ENGINE_CANDIDATES",std::to_string(node.actions.size()));
        if (cfg.systemMouse) {
            const auto available=std::count_if(node.actions.begin(),node.actions.end(),
                [](const Candidate& a){return a.allowed();});
            detail=statusMessage("INFO_ENGINE_ANALYSIS_COUNTS",std::to_string(actions.size()),
                                 std::to_string(node.actions.size()));
            node.idleReason.clear();
            if (node.actions.empty())
                node.idleReason=actions.empty()?"INFO_ENGINE_NO_CONTROLS":"INFO_ENGINE_FILTERED";
            else if (!available) node.idleReason="INFO_ENGINE_NO_ACTIONS";
            detail=statusJoin(detail,node.idleReason.empty() ?
                statusMessage("INFO_ENGINE_AVAILABLE",std::to_string(available)) : node.idleReason);
        }
        event(again ? "recheck" : "analysis", index, -1, node.label, 0, detail);
        save();
    }

    // Desktop exploration may run out of edges even with the app still open.
    // Reinspect once per dead end, then rotate through unchanged buttons or wait
    // for the screen to change. Never spend the session asking about one image.
    void resume(int& current, Image& im, Bytes& fp) {
        auto& node = nodes[current];
        const bool again = node.rechecked;
        st.reason = statusMessage(again ? "INFO_ENGINE_WAIT_CHANGE" : "INFO_ENGINE_FIND_BUTTON",number(current));
        if (again && !node.idleReason.empty()) st.reason=statusJoin(node.idleReason,st.reason);
        publish(true);
        if (again) wait(500);
        im = stable(fp);
        if (replanAfterText) return;
        const int seen = locate(fp);
        if (seen != current) {
            const int next = seen < 0 ? add(fp) : seen;
            snapshot(next, im, fp);
            event("resume", current, next, "", 0, "INFO_EVENT_WAIT_CHANGED");
            current = next;
            if (nodes[next].ready) outlines(&nodes[next]);
            return;
        }
        if (!again) {
            learn(current, im, true);
            return;
        }
        bool retry = false;
        for (auto& a : node.actions) if (a.disabled && a.eligible() && !a.backdrop && !a.covered) {
            a.disabled = false;
            retry = true;
        }
        if (retry) {
            event("resume", current, -1, "", 0, "INFO_EVENT_RECHECK");
            dirty = true;
        }
        outlines(&node);
    }

    bool verified(const Candidate& a) const {
        return a.allowed() && a.dst>=0 && a.lifetime>0 && nodes[a.dst].ready;
    }

    std::vector<Goal> catalog() {
        // A title can change with the model or locale. Bind selection to the verified
        // source, gesture and destination in this program, client geometry and mask.
        std::vector<std::string> keys;
        for (const auto& n : nodes) {
            const auto& s=n.surface;
            keys.push_back(std::to_string(s.width)+"x"+std::to_string(s.height)+"."+
                           std::to_string(s.depth)+"."+flowScreenKey(n.fp));
        }
        const auto scope=cacheName(identity)+"/";
        std::vector<Goal> out;
        for (int i=0;i<int(nodes.size());++i) {
            if (!nodes[i].ready) continue;
            for (auto& a : nodes[i].actions) {
                if (!verified(a)) continue;
                const auto id=scope+keys[i]+"/"+a.kind+"."+std::to_string(a.x)+"."+std::to_string(a.y)+
                    "."+std::to_string(a.x2)+"."+std::to_string(a.y2)+"/"+keys[a.dst];
                const auto name=a.scenario.empty()
                    ? clean(a.label,13)+" → "+clean(nodes[a.dst].label,12) : a.scenario;
                out.push_back({{id,name,number(i)+" → "+number(a.dst)+" · "+clean(a.label,18)},i,&a});
            }
        }
        return out;
    }

    void selectGoals() {
        std::set<std::string> requested(cfg.scenarios.begin(),cfg.scenarios.end());
        for (auto& g : catalog()) if (requested.count(g.info.id)) {
            selected.insert(g.action);
            goals.push_back(std::move(g));
        }
        require(!goals.empty() && goals.size()==requested.size(),
                "ERR_ENGINE_SCENARIO_CHANGED");
        randomizer.seed(static_cast<std::minstd_rand::result_type>(Clock::now().time_since_epoch().count()));
    }

    void finishGoal(const char* result,const std::string& detail) {
        auto& g=goals[activeGoal];
        const std::string status=result;
        if (status=="qa_match") { ++g.matches; lastGoal=activeGoal; }
        if (status=="qa_failed") ++g.failures;
        event(status,g.source,status=="qa_match"?g.action->dst:-1,g.info.title,0,detail);
        activeGoal=-1;
    }

    Candidate* chooseGoal(int index) {
        // Replan from the actual screen after each click and each pause. Prefer
        // selected transitions for setup, then shortest verified connecting paths.
        std::vector<Candidate*> first(nodes.size());
        std::vector<bool> reachable(nodes.size());
        for (bool picksOnly : {true,false}) {
            std::deque<int> todo{index};
            std::vector<bool> seen(nodes.size());
            std::vector<Candidate*> step(nodes.size());
            seen[index]=true;
            reachable[index]=true;
            while (!todo.empty()) {
                const auto from=todo.front();
                todo.pop_front();
                for (auto& a : nodes[from].actions) {
                    if (!verified(a) || seen[a.dst] || (picksOnly && !selected.count(&a))) continue;
                    seen[a.dst]=true;
                    todo.push_back(a.dst);
                    step[a.dst]=from==index ? &a : step[from];
                    if (reachable[a.dst]) continue;
                    reachable[a.dst]=true;
                    first[a.dst]=step[a.dst];
                }
            }
        }
        auto possible=[&](int i) {
            return reachable[goals[i].source] && verified(*goals[i].action);
        };
        if (activeGoal>=0 && !possible(activeGoal))
            finishGoal("qa_stop","INFO_EVENT_BLOCKED");
        if (activeGoal<0) {
            // Random draw without replacement among reachable goals in each round.
            std::vector<int> choices;
            int fewest=MaxCount;
            for (int i=0;i<int(goals.size());++i) if (possible(i)) {
                const auto played=goals[i].matches;
                if (played<fewest) { choices.clear(); fewest=played; }
                if (played==fewest) choices.push_back(i);
            }
            if (choices.empty()) {
                if (std::all_of(goals.begin(),goals.end(),[](const Goal& g){ return g.matches>0; }))
                    throw End{"done","DONE_ENGINE_SCENARIO"};
                if (cfg.systemMouse && (replanningQA || nodes[index].surface.popup)) return nullptr;
                throw End{"stopped","STOP_ENGINE_NO_ROUTE"};
            }
            if (choices.size()>1)
                choices.erase(std::remove(choices.begin(),choices.end(),lastGoal),choices.end());
            activeGoal=choices[std::uniform_int_distribution<int>(0,int(choices.size())-1)(randomizer)];
            auto& g=goals[activeGoal];
            ++g.starts;
            st.scenarioTitle=g.info.title;
            event("qa_start",index,-1,g.info.title,0,g.info.detail);
        }
        auto& goal=goals[activeGoal];
        return index==goal.source ? goal.action : first[goal.source];
    }

    Candidate* choose(int index) {
        if (!cfg.scenarios.empty()) {
            auto a=chooseGoal(index);
            return a && !reserved(*a) ? a : nullptr;
        }
        if (canLearn()) for (auto& a:nodes[index].actions)
            if (a.backdrop && a.allowed() && !reserved(a) && !a.count) return &a;
        // Prove the return path once, then explore the remaining dialog controls.
        if (nodes[index].surface.popup)
            for (auto& a : nodes[index].actions)
                if (a.allowed() && !reserved(a) && a.risk == "dismiss" && !a.count &&
                    (canLearn() || (a.dst >= 0 && nodes[a.dst].ready))) return &a;
        // Breadth-first search from the current screen, preserving the first gesture.
        if (canLearn()) {
            std::deque<std::pair<int,Candidate*>> todo{{index,nullptr}};
            std::vector<bool> visited(nodes.size());
            visited[index] = true;
            while (!todo.empty()) {
                const auto [screen, first] = todo.front();
                todo.pop_front();
                for (auto& a : nodes[screen].actions) {
                    if (!a.allowed() || (!first && reserved(a))) continue;
                    auto* step = first ? first : &a;
                    if (a.dst < 0 || !nodes[a.dst].ready) return step;
                    if (!visited[a.dst]) {
                        visited[a.dst] = true;
                        todo.emplace_back(a.dst, step);
                    }
                }
            }
        }
        Candidate* best = nullptr;
        for (auto& a : nodes[index].actions)
            if (a.allowed() && !reserved(a) && a.dst >= 0 && nodes[a.dst].ready && (!best || a.total < best->total)) best = &a;
        return best;
    }

    void waitForRestore(int& current, Image& im, Bytes& fp) {
        st.reason = statusMessage(hooks.restoreTarget ? "INFO_ENGINE_RESTORE" : "INFO_ENGINE_WAIT_RESTORE",
            number(current));
        publish(true);
        if (hooks.restoreTarget) restoreWindow();
        else do { wait(120); } while (hooks.targetMinimized());
        im = stable(fp);
        int seen = locate(fp);
        require(seen == current || canLearn(), "ERR_ENGINE_RESTORE_MISMATCH");
        if (seen < 0) seen = add(fp);
        snapshot(seen, im, fp);
        event("app_restored", current, seen, "", 0, "INFO_EVENT_RESTORED");
        current = seen;
        if (nodes[current].ready) outlines(&nodes[current]);
    }

    // Replay never learns from an unexpected screen or taps through a dialog.
    // Wait for a known route. Every resumed input still goes through the full
    // surface, fingerprint, patch, foreground and hit-test preflight.
    int awaitReplayScreen(Image& im, Bytes& fp, int skip=-1) {
        st.reason="INFO_ENGINE_QA_WAIT";
        event("switch_wait",skip,-1,"",0,st.reason);
        outlines();
        publish(true);
        for (;;) {
            wait(200);
            im=stable(fp);
            if (handleSaved(im,fp)) continue;
            const int seen=locate(fp);
            if (seen<0 || seen==skip || !nodes[seen].ready) continue;
            event("resume",skip,seen,"",0,"INFO_EVENT_QA_PATH");
            return seen;
        }
    }

    void execute() {
        outlines();
        if (cfg.systemMouse) blocks = readBlocks(programDir,cfg.sizeScoped,copiedFrom());
        // Discard values whose field definitions were removed between runs.
        answers.erase(std::remove_if(answers.begin(),answers.end(),[&](const auto& entry) {
            return std::find(blocks.keyboard.begin(),blocks.keyboard.end(),entry.rule)==blocks.keyboard.end();
        }),answers.end());
        // Observation deliberately bypasses all cached actions. A fresh report
        // must not replace or invalidate an existing multi-screen graph.
        if (cfg.observeOnly) {
            const auto screen = capture();
            poll();
            const auto index = add(fingerprint(screen));
            snapshot(index, screen, nodes[index].fp);
            learn(index, screen);
            throw End{"done","DONE_ENGINE_OBSERVE"};
        }
        Bytes fp;
        auto im = stable(fp);
        restore();
        if (!cfg.scenarios.empty()) selectGoals();
        const bool desktopQA=cfg.systemMouse && cfg.mode=="replay";
        while (handleSaved(im,fp)) {
            im=stable(fp);
            replanAfterText=false;
        }
        int current = locate(fp);
        if (desktopQA && (current<0 || !nodes[current].ready))
            current=awaitReplayScreen(im,fp);
        if (current >= 0 && automatic && st.transitions)
            speed(std::max({2., st.speed, savedSpeed}));
        if (current < 0) {
            require(canLearn(), "ERR_ENGINE_START_MISMATCH");
            current = add(fp);
        }
        snapshot(current, im, fp);
        if (nodes[current].ready) outlines(&nodes[current]);
        int repairs = 0;
        const auto recheckBeforeDown=[&] {
            require(++repairs<=12,"ERR_ENGINE_INPUT_LOCATION");
            st.reason="INFO_ENGINE_RECHECK";
            wait(100);
        };
        while (true) {
            wait();
            if (replanAfterText) {
                replanAfterText=false;
                im=stable(fp);
                if (handleSaved(im,fp)) {replanAfterText=true;continue;}
                int next=locate(fp);
                if (desktopQA && (next<0 || !nodes[next].ready)) next=awaitReplayScreen(im,fp);
                if (next<0) next=add(fp);
                current=next;
                snapshot(current,im,fp);
                outlines(nodes[current].ready ? &nodes[current] : nullptr);
                continue;
            }
            if (handleSaved(im,fp)) {replanAfterText=true;continue;}
            auto& src = nodes[current];
            if (!src.ready) learn(current, im);
            else if (!src.rechecked && canLearn() &&
                    std::any_of(src.actions.begin(),src.actions.end(),[](const Candidate& candidate) {
                        return candidate.verify && candidate.scope==BlockScope::None;
                    })) learn(current,im,true);
            if (cfg.systemMouse && !src.backdropChecked && !src.surface.popup) {
                const auto count=src.actions.size();
                checkBackdrop(src,im);
                if (src.actions.size()!=count) {
                    stats();
                    event("recheck",current,-1,src.label,0,"INFO_EVENT_BACKDROP");
                    save();
                }
                outlines(&src);
            }
            const auto beforeChoice=pausedTime;
            if (replanAfterText) continue;
            auto* a = choose(current);
            if (!a) {
                if (cfg.systemMouse && canLearn()) {
                    resume(current, im, fp);
                    continue;
                }
                if (desktopQA && (replanningQA || src.surface.popup)) {
                    current=awaitReplayScreen(im,fp,current);
                    snapshot(current,im,fp);
                    outlines(&nodes[current]);
                    continue;
                }
                throw End{"done", cfg.mode == "replay" ? "DONE_ENGINE_NO_PATH" : "DONE_ENGINE_EXPLORED"};
            }
            replanningQA=false;
            st.reason = statusMessage("INFO_ENGINE_ACTION",src.label,a->label);
            publish(true);
            wait(static_cast<int>(std::round(cfg.baseDelayMs / st.speed)));
            if (replanAfterText) continue;
            // A pause can also invalidate a later step of this route. Replan before any delivery.
            if (activeGoal>=0 && beforeChoice!=pausedTime) continue;
            // A pause editor can retire this candidate while the input is queued.
            if (!a->allowed()) continue;
            // Recheck the entire viewport and the specific hit area after analysis or pacing.
            auto before = capture();
            if (replanAfterText) continue;
            auto beforeFP = fingerprint(before);
            rememberFrame(before,beforeFP);
            showRecognized(beforeFP);
            if (!(src.surface == active) || !matches(src.fp, beforeFP) || !verifyBackdrop(src,*a,before)
                || !matches(a->startPatch, patch(before, a->x, a->y), true)
                || (a->kind == "swipe" && !matches(a->endPatch, patch(before, a->x2, a->y2), true))) {
                event("mismatch", current, -1, a->label, 0, "INFO_EVENT_MISMATCH");
                if (!cfg.systemMouse || (!desktopQA && !canLearn()))
                    throw End{"error","ERR_ENGINE_BUTTON_MOVED"};
                // A changing screen must be inspected again before any click.
                im = stable(fp);
                if (replanAfterText) continue;
                int seen = locate(fp);
                if (desktopQA) {
                    replanningQA=true;
                    if (seen<0 || !nodes[seen].ready) seen=awaitReplayScreen(im,fp);
                    // Never mark a route as failed if the popup beat us to mouse-down.
                    if (seen==current && (!(src.surface==active) || !verifyBackdrop(src,*a,im) ||
                            !matches(a->startPatch,patch(im,a->x,a->y),true) ||
                            (a->kind=="swipe" && !matches(a->endPatch,patch(im,a->x2,a->y2),true))))
                        a->disabled=true;
                    current=seen;
                    snapshot(current,im,fp);
                    outlines(&nodes[current]);
                    continue;
                }
                if (seen < 0) seen = add(fp);
                snapshot(seen, im, fp);
                if (seen == current) {
                    a->disabled = true;
                    dirty = true;
                    if (!src.rechecked) learn(current, im, true);
                }
                current = seen;
                outlines(nodes[current].ready ? &nodes[current] : nullptr);
                continue;
            }
            poll();
            if (paused() || !a->allowed()) continue;
            if (activeGoal>=0 && beforeChoice!=pausedTime) continue;
            if (hooks.prepareInput) {
                bool ready = false;
                try { ready = hooks.prepareInput(); }
                catch (const std::exception& ex) {
                    poll();
                    if (!cfg.systemMouse || !transientRead(captureCode(ex.what())) ||
                        (hooks.targetClosed && hooks.targetClosed())) throw;
                }
                if (!ready) {
                    recheckBeforeDown();
                    continue;
                }
            }
            std::string detail = a->kind;
            if (a->kind != "back")
                detail += " (" + std::to_string(a->x) + ", " + std::to_string(a->y) + ")";
            if (a->kind == "swipe")
                detail += " → (" + std::to_string(a->x2) + ", " + std::to_string(a->y2) + ")";
            detail=statusMessage(activeGoal<0 ? "INFO_EVENT_GESTURE" :
                goals[activeGoal].action==a ? "INFO_EVENT_VERIFY" : "INFO_EVENT_ROUTE",detail);
            poll();
            if (paused() || !a->allowed()) continue;
            if (playbackForms()) {
                Node live;
                live.surface=active;live.fp=beforeFP;
                // A manual form wins even when the last learned picture was
                // slightly different or a rule arrived during the pacing wait.
                if (reserved(*a) || (!consumed() && formHere(live))) { replanAfterText=true;continue; }
            }
            if (!cfg.systemMouse) outlines();
            // Hosts without interactive prompts can only use an explicit
            // binding supplied during this run.
            if (!playbackForms() && a->kind=="tap" && hooks.typeText && hooks.pauseAfterText) {
                const auto field=std::find_if(bindings.begin(),bindings.end(),[&](const Binding& b){
                    return b.screen.applies(src,cfg.mask) && b.screen.area.hits(src.surface,*a);
                });
                if (field!=bindings.end()) {
                    queueForm(*field);
                    resumeKeyboard();
                    continue;
                }
                if (std::any_of(blocks.keyboard.begin(),blocks.keyboard.end(),[&](const ScreenBlock& b){
                    return b.applies(src,cfg.mask) && b.area.hits(src.surface,*a);
                })) {
                    holdKeyboard("INFO_ENGINE_SET_VALUE");
                    continue;
                }
            }
            const auto sent = Clock::now();
            const auto pause = pausedTime;
            try { hooks.perform(*a); }
            catch (const InputRepaired&) {
                // The cursor moved, but the platform confirmed no button-down was attempted.
                poll();
                if (paused()) continue; // A requested pause did not repair or deliver anything.
                recheckBeforeDown();
                continue;
            }
            repairs = 0;
            ++st.actions;
            event("input", current, -1, a->label, 0, detail);
            ++a->count;
            if (a->total < MaxCount-1) ++a->total;
            const auto latency = [&] {
                return static_cast<int>(std::chrono::duration_cast<std::chrono::milliseconds>(
                    Clock::now()-sent-(pausedTime-pause)).count());
            };
            const auto checkMaximize = [&] {
                if (!cfg.systemMouse || src.surface.popup || a->kind != "tap" ||
                    !hooks.targetMaximized || !hooks.targetMaximized()) return;
                // The adapter verified root expansion after delivery. Persist it even if
                // the user restored the original size before the next stable capture.
                const int ms = latency();
                remember(src, *a, "app_maximized");
                stats();
                save();
                event("app_maximized", current, -1, a->label, ms, statusJoin(detail,"INFO_EVENT_MAXIMIZED"));
                outlines();
                throw End{"stopped", "STOP_ENGINE_MAXIMIZED"};
            };
            try {
                im = stable(fp, &beforeFP, a->kind == "tap");
                // A manual submission must not become a transition for the
                // last unrelated click, or count as a QA match/failure.
                if (replanAfterText) continue;
                // A transient dialog can be still for two paints. Give it a
                // chance to yield the expected screen before scoring a failure.
                if (desktopQA && a->dst>=0 && active.popup && locate(fp)!=a->dst) {
                    for (int check=0; check<2; ++check) {
                        wait(150);
                        im=stable(fp,nullptr,a->kind=="tap");
                        if (replanAfterText || !active.popup || locate(fp)==a->dst) break;
                    }
                    if (replanAfterText) continue;
                }
            } catch (const std::exception& failure) {
                // Never learn from a failed injection, Esc, a covered client or a missing popup.
                if (!cfg.systemMouse || a->kind != "tap" || cancelled || (hooks.cancel && hooks.cancel())) throw;
                const int ms = latency();
                const bool closed = hooks.targetClosed && hooks.targetClosed();
                if (!closed && (!hooks.targetMinimized || !hooks.targetMinimized())) {
                    checkMaximize();
                    // Only retain the pre-click image for a confirmed excursion.
                    // Later QA/analysis/storage errors cannot blame a previous tap.
                    if (hooks.review && captureCode(failure.what())=="ERR_CAPTURE_AREA") {
                        delivered.emplace(current,static_cast<const Action&>(*a));
                        deliveredFrame=std::move(before);
                    }
                    throw;
                }
                const char* result = closed ? "app_closed" : "app_minimized";
                remember(src, *a, result);
                stats();
                // Persist before waiting: stopping or timing out must not undo this observation.
                save();
                if (closed) {
                    event(result, current, -1, a->label, ms, statusJoin(detail,"INFO_EVENT_CLOSED"));
                    ++st.errors;
                    throw End{"error", statusMessage("ERR_ENGINE_CLOSED_ON_CLICK",number(current),a->label)};
                }
                event(result, current, -1, a->label, ms, statusJoin(detail,"INFO_EVENT_MINIMIZED"));
                if (cfg.maxInputs > 0 && st.actions >= cfg.maxInputs) {
                    if (hooks.restoreTarget) restoreWindow();
                    throw End{"done","DONE_ENGINE_MINIMIZED"};
                }
                waitForRestore(current, im, fp);
                continue;
            }
            checkMaximize();
            const int ms = latency();
            const int known = a->dst;
            int next = locate(fp);
            const bool returned = a->kind == "tap" && src.surface.depth > active.depth;
            if (returned) remember(src, *a, "popup_closed");
            if (next >= 0) snapshot(next, im, fp);
            if (desktopQA && known>=0 && next!=known) {
                // Keep the original verified edge intact. The same popup can
                // return to several parents. Report this outcome, then replan.
                const auto detailQA=next<0 ? statusMessage("INFO_EVENT_EXPECTED_UNKNOWN",number(known)) :
                    statusMessage("INFO_EVENT_EXPECTED_ACTUAL",number(known),number(next));
                if (returned) event("popup_closed",current,next,a->label,ms,"INFO_EVENT_PARENT");
                event("mismatch",current,next,a->label,ms,detailQA);
                if (activeGoal>=0) finishGoal("qa_failed",detailQA);
                replanningQA=true;
                ++st.errors;
                if (next!=current) ++st.changes;
                else a->disabled=true;
                times.push_back(ms);
                stats();
                if (outcomesDirty) save();
                if (cfg.maxInputs>0 && st.actions>=cfg.maxInputs)
                    throw End{"done","DONE_ENGINE_QA_MISMATCH"};
                if (next<0 || !nodes[next].ready) {
                    next=awaitReplayScreen(im,fp);
                    snapshot(next,im,fp);
                }
                current=next;
                outlines(&nodes[current]);
                continue;
            }
            if (known >= 0 && next != known && (!cfg.systemMouse || !canLearn())) {
                a->disabled = true;
                dirty = true;
                if (returned) event("popup_closed", current, next, a->label, ms, "INFO_EVENT_PARENT");
                event("mismatch", current, next, a->label, ms, statusMessage("INFO_EVENT_EXPECTED",number(known)));
                if (activeGoal>=0)
                    throw End{"error",next<0 ? statusMessage("ERR_ENGINE_QA_NEW_SCREEN",number(known)) :
                        statusMessage("ERR_ENGINE_QA_MISMATCH",number(known),number(next))};
                throw End{"error","ERR_ENGINE_PATH_DEVIATION"};
            }
            if (next < 0) {
                next = add(fp);
                snapshot(next, im, fp);
            }
            if (known >= 0 && next != known) {
                event("branch", current, next, a->label, ms, statusMessage("INFO_EVENT_BRANCH",number(known)));
                a->retire();
            }
            times.push_back(ms);
            if (next == current) {
                a->disabled = true;
                event("unchanged", current, next, a->label, ms,
                      a->backdrop ? "INFO_EVENT_NO_CHANGE" :
                      cfg.systemMouse && canLearn() ? "INFO_EVENT_PRIORITY" : "INFO_EVENT_EXCLUDED");
            } else {
                ++st.changes;
                if (known == next) ++st.repeats;
                a->dst = next;
                ++a->observed;
                if (a->lifetime < MaxCount-1) ++a->lifetime;
                if (returned) event("popup_closed", current, next, a->label, ms, "INFO_EVENT_PARENT");
                else event("changed", current, next, a->label, ms);
                if (automatic && cfg.rampEvery > 0 && cfg.rampStep > 0 &&
                    st.changes % cfg.rampEvery == 0) speed(st.speed + cfg.rampStep);
            }
            if (activeGoal>=0 && goals[activeGoal].action==a && known==next)
                finishGoal("qa_match","INFO_EVENT_MATCH");
            // The graph keeps the learned edge while an active manual rule
            // suppresses it in both route selection and the run report.
            if (a->risk=="block") a->exclude(a->minimize,a->maximize);
            if (nodes[next].ready) outlines(&nodes[next]);
            stats();
            dirty = true;
            if (outcomesDirty || a->backdrop || known < 0 || st.actions % 20 == 0) save();
            if (cfg.maxInputs > 0 && st.actions >= cfg.maxInputs)
                throw End{"done","DONE_ENGINE_INPUT_LIMIT"};
            current = next;
        }
    }

    Json result() {
        Json data = graph(false);
        if (cfg.sizeScoped) data["clientSize"]=programDir.filename().u8string();
        data.update({{"app",clean(cfg.app)},{"program",programName(cfg.key,cfg.systemMouse)},
                     {"mode",cfg.mode},{"state",st.phase},
                     {"started",started},{"systemMouse",cfg.systemMouse},{"auto",automatic},{"mask",cfg.mask},
                     {"observeOnly",cfg.observeOnly},{"maxInputs",cfg.maxInputs},
                     {"baseDelayMs",cfg.baseDelayMs},{"rampEvery",cfg.rampEvery},{"rampStep",cfg.rampStep},
                     {"restored",restored},{"duration",duration},{"elapsed",st.elapsed},
                     {"screens",st.screens},{"buttons",st.buttons},{"transitions",st.transitions},
                     {"actions",st.actions},{"errors",st.errors},{"changes",st.changes},
                     {"blocked",st.blocked},{"repeats",st.repeats},{"calls",st.calls},{"events",recent}});
        recordStatus(data,"reason",st.reason);
        if (!cfg.reportMessages.language.empty()) data["reasonLanguage"]=cfg.reportMessages.language;
        if (hooks.diagnostics) data["capture"]=captureTrace();
        for (const auto& g : goals)
            data["scenarios"].push_back({{"id",g.info.id},{"title",g.info.title},{"detail",g.info.detail},
                {"started",g.starts},{"matched",g.matches},{"failed",g.failures},
                {"interrupted",g.starts-g.matches-g.failures}});
        if (!times.empty()) {
            std::sort(times.begin(), times.end());
            const auto n = times.size();
            const double p50 = (times[(n-1)/2] + times[n/2]) / 2.;
            data["timing"] = {{"samples",n},{"p50",p50},{"p95",times[(95*n-1)/100]},{"max",times.back()}};
        }
        return data;
    }

    void error(const std::string& msg) {
        st.phase = "error";
        st.reason = msg;
        ++st.errors;
        try { event("error", -1, -1, "", 0, st.reason); } catch (...) {}
    }

    Status runSession() {
        start = Clock::now();
        st.phase = "running";
        st.reason = "INFO_ENGINE_FIRST_SCREEN";
        try {
            started = stamp();
            require(!cfg.root.empty(), "ERR_ENGINE_OUTPUT_REQUIRED");
            fs::create_directories(cfg.root);
            const auto name = programName(cfg.key,cfg.systemMouse);
            programDir = programDirectory(cfg.root,name,cfg.systemMouse);
            fs::create_directory(programDir);
            if (cfg.sizeScoped) {
                // Pin before the first frame, including a pause before analysis.
                // The first capture must validate this root, never redefine it.
                root={cfg.clientWidth,cfg.clientHeight};
                require(cfg.systemMouse && root.valid(),"ERR_ENGINE_TARGET_SIZE");
                programDir=sizeDirectory(programDir,root.width,root.height);
                fs::create_directory(programDir);
            }
            for (int seq = 1; seq <= 10000; ++seq) {
                const auto dir = programDir / (started + "_" + std::to_string(seq));
                if (fs::create_directory(dir)) { st.folder = dir; break; }
            }
            require(!st.folder.empty(), "ERR_ENGINE_RUN_DIRECTORY");
            log.open(st.folder / "events.jsonl", std::ios::binary);
            require(bool(log), "ERR_ENGINE_EVENT_CREATE");
            require(cfg.scenarios.empty() || (cfg.systemMouse && cfg.mode=="replay" && !cfg.observeOnly),
                    "ERR_ENGINE_SCENARIO_MODE");
            require(cfg.mode == "auto" || cfg.mode == "learn" || cfg.mode == "replay", "ERR_ENGINE_MODE");
            require(!cfg.key.empty() && cfg.mask >= 0 && cfg.mask <= 50, "ERR_ENGINE_TARGET_SETTINGS");
            require(cfg.baseDelayMs >= 0 && cfg.rampEvery >= 0 && cfg.maxInputs >= 0
                    && std::isfinite(cfg.rampStep) && cfg.rampStep >= 0, "ERR_ENGINE_TIMING");
            if (cfg.observeOnly) require(hooks.capture && hooks.analyze, "ERR_ENGINE_ANALYSIS_HOOKS");
            else require(hooks.capture && hooks.perform, "ERR_ENGINE_INPUT_HOOKS");
            publish(true);
            execute();
        } catch (const End& end) {
            st.phase = end.phase;
            st.reason = end.reason;
        } catch (const Json::exception&) {
            error("ERR_ENGINE_INPUT_FORMAT");
        } catch (const fs::filesystem_error&) {
            error("ERR_ENGINE_FILE_ACCESS");
        } catch (const std::exception& ex) {
            if (cancelled || (hooks.cancel && hooks.cancel())) {
                st.phase = "stopped";
                st.reason = "STOP_ENGINE_USER";
            } else error(safeStatus(ex.what(),"ERR_ENGINE_RUN"));
        } catch (...) {
            error("ERR_ENGINE_RUN");
        }
        if (activeGoal>=0) {
            if (st.phase=="error" && !st.errors) ++st.errors;
            try { finishGoal(st.phase=="error" ? "qa_failed" : "qa_stop",st.reason); }
            catch (...) { error("ERR_ENGINE_SCENARIO_WRITE"); }
        }
        const bool reviewError = st.phase == "error" && delivered.has_value();
        st.elapsed = std::round(elapsed()*1000)/1000;
        stats();
        try { save(); }
        catch (const fs::filesystem_error&) { error("ERR_ENGINE_PATH_ACCESS"); }
        catch (const std::runtime_error& ex) { error(safeStatus(ex.what(),"ERR_ENGINE_PATH_SAVE")); }
        catch (...) { error("ERR_ENGINE_PATH_SAVE"); }
        if (log.is_open()) log.close();
        if (!st.folder.empty()) {
            try {
                auto data = result();
                writeFile(st.folder / "result.json", dump(data));
                writeFile(st.folder / "report.html", report(data));
                if (!nodes.empty() && !refreshFlowMap(programDir,cfg.systemMouse,cfg.sizeScoped))
                    st.reason = statusJoin(st.reason,"ERR_ENGINE_FLOW_UPDATE");
            } catch (...) { error("ERR_ENGINE_RESULT_SAVE"); }
        }
        if (reviewError) {
            try { offerReview(); } catch (...) {} // Keep the original failure if review is unavailable.
        }
        if (st.phase != "done" && !(cfg.systemMouse && st.phase == "stopped")) outlines();
        if (hooks.publish) hooks.publish(st);
        return st;
    }
};

} // namespace

bool refreshFlowMap(const std::filesystem::path& dir, bool desktop, bool sized) {
    try {
        static std::mutex mapLock;
        std::lock_guard<std::mutex> guard(mapLock);
        const auto model = mapData(dir,desktop,sized);
        if (model.at("nodes").empty()) return false;
        writeFile(dir/"flowmap.html",flowDocument(model));
        return true;
    } catch (...) {
        // A report or analysis remains usable even if the optional map could not be saved.
        return false;
    }
}

LearningCounts desktopLearning(const fs::path& root, const std::string& key,
                               int /*legacyMask*/, int width, int height, bool sized) {
    Config cfg;
    cfg.key=key;
    cfg.sizeScoped=sized;
    cfg.systemMouse=true;
    Hooks hooks;
    Session reader(cfg,hooks);
    reader.root={width,height};
    if (!reader.root.valid()) return {};
    reader.programDir=desktopProfile(root,key,width,height,sized);
    reader.identify();
    if (!fs::exists(reader.cacheFile)) return {};
    const auto db=reader.readCache();
    const auto& rows=db.at("nodes");
    require(rows.is_array());
    LearningCounts counts;
    for (const auto& row : rows) {
        const auto& buttons=row.at("actions");
        require(row.at("id")==number(counts.screens) && buttons.is_array() && buttons.size()<=MaxActions);
        ++counts.screens;
        counts.buttons+=static_cast<int>(buttons.size());
    }
    return counts;
}

std::vector<Scenario> scenarios(const fs::path& root, const std::string& key,
                                int /*legacyMask*/, int width, int height, bool sized) {
    try {
        Config cfg;
        cfg.key=key;
        cfg.sizeScoped=sized;
        cfg.root=root;
        cfg.mode="replay";
        cfg.systemMouse=true;
        Hooks hooks;
        Session reader(cfg,hooks);
        reader.root={width,height};
        require(reader.root.valid(),"ERR_ENGINE_TARGET_SIZE");
        reader.programDir=desktopProfile(root,key,width,height,sized);
        reader.identify();
        if (!fs::exists(reader.cacheFile)) return {};
        reader.blocks=readBlocks(reader.programDir,sized);
        reader.restore();
        std::vector<Scenario> out;
        for (auto& goal : reader.catalog()) out.push_back(std::move(goal.info));
        return out;
    } catch (const Json::exception&) {
        throw std::runtime_error("ERR_ENGINE_SCENARIO_FORMAT");
    } catch (const fs::filesystem_error&) {
        throw std::runtime_error("ERR_ENGINE_SCENARIO_READ");
    }
}

ScreenInspector desktopInspector(const fs::path& root, const std::string& key, int /*legacyMask*/, bool sized) {
    struct Index {
        Config cfg;
        Hooks hooks;
        std::unique_ptr<Session> reader;
        fs::file_time_type modified{};
        std::uintmax_t size = 0;
        std::vector<Outline> boxes;
    };
    const auto index = std::make_shared<Index>();
    index->cfg.root = root;
    index->cfg.sizeScoped = sized;
    index->cfg.key = key;
    index->cfg.mode = "replay";
    index->cfg.systemMouse = true;
    index->hooks.outline = [p=index.get()](const auto& boxes) { p->boxes = boxes; };
    return [index](const Image& im, std::vector<Outline>& boxes) {
        boxes.clear();
        const auto& cfg = index->cfg;
        if (im.popup ? im.popupDepth < 1 : im.popupDepth != 0)
            return false;
        try {
            const Surface owner{im.rootWidth ? im.rootWidth : im.width, im.rootHeight ? im.rootHeight : im.height};
            const auto dir=desktopProfile(cfg.root,cfg.key,owner.width,owner.height,cfg.sizeScoped);
            auto& reader = index->reader;
            if (!reader || !(reader->root == owner) || reader->programDir != dir) {
                reader = std::make_unique<Session>(cfg,index->hooks);
                reader->root = owner;
                reader->programDir = dir;
                reader->identify();
            }
            reader->validateFrame(im);
            const auto& file = reader->cacheFile;
            require(!fs::is_symlink(file));
            const auto currentFP=fingerprint(im);
            const auto manual=[&] {
                Node page;page.surface=reader->active;page.fp=currentFP;
                boxes=reader->boxesFor(&page);
                return !boxes.empty();
            };
            if (!fs::exists(file)) {
                reader->blocks=readBlocks(dir,cfg.sizeScoped);
                reader->nodes.clear();
                reader->outcomes.clear();
                return manual();
            }
            require(fs::is_regular_file(file));
            const auto modified = fs::last_write_time(file);
            const auto size = fs::file_size(file);
            auto current = readBlocks(dir,cfg.sizeScoped);
            if (reader->nodes.empty() || index->modified != modified || index->size != size || reader->blocks != current) {
                reader->blocks = std::move(current);
                reader->outcomes.clear();
                reader->restore();
                require(modified == fs::last_write_time(file) && size == fs::file_size(file));
                index->modified = modified;
                index->size = size;
            }
            const int i = reader->locate(currentFP);
            if (i < 0 || !reader->nodes[i].ready) return manual();
            auto& node = reader->nodes[i];
            auto saved = node.actions;
            node.minimizeBox = captionMinimize(im, im.height*cfg.mask/100, node.maximizeBox);
            reader->applyCaption(node);
            reader->checkBackdrop(node,im);
            auto live=node;
            live.fp=currentFP;
            reader->outlines(&live);
            reader->marked=nullptr;
            node.actions = std::move(saved);
            boxes = std::move(index->boxes);
            return true;
        } catch (const std::exception&) {
            index->reader.reset();
            return false;
        }
    };
}

// The host gives one selected target its own store. Never share a global
// cache across K1QC windows. Probes, reports and observations do not use it.
struct TextInputs {
    std::string key;
    // Rules in a different size directory may have identical popup geometry.
    // Pruning one directory's removed fields must leave all others intact.
    std::map<std::pair<int,int>,std::vector<Session::FieldAnswer>> answers;
};

std::shared_ptr<TextInputs> makeTextInputs() {
    return std::make_shared<TextInputs>();
}

Status run(const Config& requested, const Hooks& hooks) {
    // Keep the zero-mask v4 key for existing full-window profiles. Only
    // private legacy readers may select a different mask on the desktop.
    Config cfg=requested;
    if (cfg.systemMouse) cfg.mask=0;
    if (!hooks.textInputs || !cfg.systemMouse || cfg.observeOnly || cfg.key.empty())
        return Session(cfg,hooks).runSession();
    auto& saved=*hooks.textInputs;
    if (saved.key!=cfg.key) {
        saved.answers.clear();
        saved.key=cfg.key;
    }
    const auto size=cfg.sizeScoped ? std::make_pair(cfg.clientWidth,cfg.clientHeight) : std::make_pair(0,0);
    return Session(cfg,hooks,&saved.answers[size]).runSession();
}
} // namespace BOSS::Automation

namespace BOSS::Automation {
std::vector<Action> navigationControls(const std::string& text) {
    using std::string;
    auto nodes=nlohmann::json::parse(text);
    static const char* allowed[]={"홈","목록","목록 보기","상세","상세 보기","메뉴","처음으로",
        "뒤로 가기","뒤로","이전 페이지","다음 페이지","home","list","details","menu",
        "back","navigate up","previous page","next page"};
    std::vector<Action> out;
    if(!nodes.is_array()) throw std::runtime_error("ERR_ENGINE_ELEMENT_FORMAT");
    for(const auto& n:nodes) {
        if(out.size()>=18) break;
        int l=n.at("left"),t=n.at("top"),r=n.at("right"),b=n.at("bottom");
        if(l<0 || t<0 || r>16384 || b>16384 || r<l || b<t || r-l<16 || b-t<16) continue;
        int x=(l+r)/2,y=(t+b)/2,d=(b-t)/4;
        if(n.value("clickable",false)) {
            string name=n.at("label"),label=name;
            for(auto& c:label) if(c>='A' && c<='Z') c=char(c-'A'+'a');
            if(std::find(std::begin(allowed),std::end(allowed),label)!=std::end(allowed))
                out.push_back({name,"tap","safe","화면 이동",x,y,x,y,l,t,r,b});
        } else if(b-t>=96) {
            if(n.value("scrollForward",false)) out.push_back({"아래로 스크롤","swipe","safe","목록 이동",x,y+d,x,y-d,l,t,r,b});
            if(n.value("scrollBackward",false) && out.size()<18)
                out.push_back({"위로 스크롤","swipe","safe","목록 이동",x,y-d,x,y+d,l,t,r,b});
        }
    }
    return out;
}

std::string describe(const std::string& name,const std::vector<Action>& nodes) {
    auto list=nlohmann::json::array();
    for(const auto& a:nodes) {
        list.push_back({{"label",a.label},{"kind",a.kind},{"expected",a.expected},{"risk",a.risk},
                        {"x",a.x},{"y",a.y},{"x2",a.x2},{"y2",a.y2}});
        writeBounds(list.back(),a);
    }
    return nlohmann::json{{"screen",name},{"actions",list}}.dump();
}
}

#pragma once

#include <vector>
#include <filesystem>
#include <functional>
#include <memory>
#include <unordered_map>
#include <string>

namespace BOSS::Automation {
// Worker transport only. At the widget boundary the code, arguments and
// optional second notice are separate fields. Never put typed text here.
inline bool isStatusCode(const std::string& key) {
    const auto n=key.find('_');
    if (key.size()>80 || n==std::string::npos || n+1==key.size()) return false;
    const auto kind=key.substr(0,n);
    return (kind=="ERR" || kind=="INFO" || kind=="STOP" || kind=="DONE" || kind=="WARN") &&
        key.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_")==std::string::npos;
}
inline std::string statusCode(const std::string& value) {
    return value.substr(0,value.find_first_of("|~"));
}
inline std::string statusNotice(const std::string& value) {
    const auto pos=value.find('~');
    return pos==std::string::npos ? std::string{} : value.substr(pos+1);
}
inline std::string statusArg(const std::string& value,unsigned index) {
    size_t p=0;
    for (unsigned i=0;i<index;++i) {
        p=value.find_first_of("|~",p);
        if (p==std::string::npos || value[p]!='|') return {};
        ++p;
    }
    return value.substr(p,value.find_first_of("|~",p)-p);
}
inline std::string statusParam(std::string value) {
    if (value.size()>96) {
        size_t n=96;
        while (n && (value[n]&0xc0)==0x80) --n;
        value.resize(n);
    }
    for (auto& c:value)
        if (static_cast<unsigned char>(c)<32 || c==127 || c=='|' || c=='~') c=' ';
    return value.empty() ? "—" : value;
}
inline std::string statusMessage(const std::string& code,const std::string& a) {
    return code+'|'+statusParam(a);
}
inline std::string statusMessage(const std::string& code,const std::string& a,const std::string& b) {
    return statusMessage(code,a)+'|'+statusParam(b);
}
inline std::string statusJoin(const std::string& first,const std::string& second) {
    return first.empty() ? second : second.empty() ? first : first+'~'+second;
}
// Never present a raw exception (which may include a path or remote response).
inline std::string safeStatus(const std::string& value,const std::string& fallback) {
    if (isStatusCode(value)) return value;
    // Only probe indices and numeric RPC error codes cross an exception boundary.
    const auto code=statusCode(value);
    const auto arg=statusArg(value,1);
    if (arg.empty() || value!=code+'|'+arg) return fallback;
    if (code=="ERR_CAPTURE_OVERLAY" && arg.size()==1 && arg[0]>='1' && arg[0]<='9') return value;
    if (code=="ERR_AGENT_THREAD_RPC" || code=="ERR_AGENT_TURN_RPC") {
        const size_t offset=arg.front()=='-' ? 1 : 0;
        if (arg.size()>offset && arg.size()<=offset+10 &&
            arg.find_first_not_of("0123456789",offset)==std::string::npos) return value;
    }
    return fallback;
}

// The widget supplies a snapshot of its own display strings for offline
// reports. Workers never read the live DOM or choose a display language.
struct ReportMessages {
    std::string language;
    std::unordered_map<std::string,std::string> parts;
    std::string format(const std::string& value) const {
        const auto key=statusCode(value);
        if (!isStatusCode(key)) return value;
        const auto it=parts.find(key);
        if (parts.empty()) return key;
        // A translated sentence can start or end with a parameter.
        std::string out=it==parts.end() ? std::string{} : it->second;
        for (unsigned i=1;i<=2;++i) {
            const auto arg=statusArg(value,i);
            if (arg.empty()) break;
            out+=arg;
            const auto tail=parts.find(key+"_"+std::to_string(i));
            if (tail!=parts.end()) out+=tail->second;
        }
        if (out.empty()) return key;
        return out;
    }
    std::string display(const std::string& value) const {
        const auto more=statusNotice(value);
        return more.empty() || !isStatusCode(statusCode(value)) ? format(value)
            : format(value)+" · "+format(more);
    }
};

// Derive the storage name from a verified executable path or Android package.
std::string programName(const std::string& path, bool desktop);
// K1QC only. An immutable logical key in basename.exe form. Never use this to open a window.
std::string desktopLearningKey(const std::string& path, const std::string& title);
// Resolve one direct child of the storage root. Reuse its original spelling.
std::filesystem::path programDirectory(const std::filesystem::path& root, const std::string& name, bool desktop);
// Resolve one physical client-size directory below the selected program.
// This is a read-only path check. A chooser must not create a new profile.
std::filesystem::path sizeDirectory(const std::filesystem::path& programDir, int width, int height);
// Move old data only on first use. An existing root, even an empty one, is authoritative.
void prepareStorage(const std::filesystem::path& root, const std::filesystem::path& legacy, bool desktop);
// Compatibility for other automation views still using a site-specific Runs directory.
void migrateStorage(const std::filesystem::path& root, bool desktop, const std::string& name = {});

// Rebuild the local map from the selected program's saved reports and screenshot paths.
// In sized mode the directory is the size directory itself, not the app root.
bool refreshFlowMap(const std::filesystem::path& directory, bool desktop, bool sized=false);

struct Image {
    int width=0, height=0;
    std::vector<unsigned char> rgb;
    // RGB and action coordinates belong to the active client. Zero defaults to its size.
    bool popup = false;
    int rootWidth = 0, rootHeight = 0;
    int popupDepth = 0; // Number of owner windows between the active client and the root, including the root.
    long long clientId = 0; // Live desktop capture identity. Never persisted as user-area data.
};

// Optional, local-only desktop trace. The session and device share a single worker.
struct CaptureDiagnostics {
    std::string method;
    long long hostPid=0, hostHwnd=0, targetPid=0, targetHwnd=0;
    long long surface=0, lastInput=0;
    int width=0, height=0;
    Image uniform; // Only the first failed, verified frame. Never used as model input.
    bool uniformSeen=false;
    bool virtualMouse=false;
};

struct Action {
    std::string label, kind, risk, expected;
    int x = 0, y = 0, x2 = 0, y2 = 0;
    // Optional visible control in target-client pixels. Never changes input coordinates.
    int left = 0, top = 0, right = 0, bottom = 0;
};

enum class BlockScope { None, Screen, Program, Keyboard, Next };

struct Outline {
    // Half-open bounds in target-client pixels. No host offsets or scaling applied.
    int left, top, right, bottom;
    std::string risk;
    bool disabled, approximate;
    bool minimize = false; // Distinguish minimize from other excluded controls on this screen.
    bool maximize = false; // Main-window maximize or full-screen control.
    BlockScope scope=BlockScope::None; // Operator decision only. Automatic protections stay separate.
};

struct Config {
    std::string key, app, mode = "auto";
    std::filesystem::path root;
    int seconds = 15, mask = 0; // Legacy cache field. Desktop runs always use the whole client.
    double speed = 1;
    bool automatic = true;
    // Delay before each gesture, divided by the current speed. Ramp steps
    // count confirmed screen changes. Zero disables stepping or the input cap.
    int baseDelayMs = 800, rampEvery = 5;
    double rampStep = 0.5;
    int maxInputs = 0;
    // Inspect one frame without loading or replacing learned paths.
    bool observeOnly = false;
    // System mouse playback has a separate cache. Escape is reserved for the operator.
    bool systemMouse = false;
    // Empty uses ordinary playback. Explicit IDs must all match the restored desktop graph.
    std::vector<std::string> scenarios{};
    // Optional original K1QC title, frozen at selection. Never taken from a popup.
    std::string windowTitle{};
    ReportMessages reportMessages{};
    // Windows K1QC pins a run to its selected main client, including when an
    // owned dialog is the visible surface. All other hosts keep flat storage.
    bool sizeScoped=false;
    int clientWidth=0, clientHeight=0;
};

struct Status {
    std::string phase, reason;
    int screens = 0, buttons = 0, changes = 0, actions = 0, transitions = 0;
    int repeats = 0, errors = 0, blocked = 0, calls = 0;
    double elapsed = 0, speed = 1;
    std::filesystem::path folder;
    std::string scenarioTitle{};
};

// Restart preflight only when the platform confirms that no press was attempted.
struct InputRepaired {};

struct Review {
    Action button; // Last delivered gesture, in the source screen's client coordinates.
    Image frame; // Exact masked client frame validated immediately before that input.
    std::filesystem::path capture; // Original masked PNG of that screen, empty if unavailable.
    int width = 0, height = 0;
    std::function<bool()> save; // Only the screen where the action occurred.
    std::function<bool()> saveAll; // All screens in the same program, after explicit confirmation.
};

// The value is supplied locally in a masked dialog. Never serialize it into an
// action, the learning profile, the DOM or diagnostics.
struct KeyboardText {
    std::string value;
    static bool valid(const char* data, std::size_t size) noexcept {
        if (!data || !size || size>128) return false;
        const auto p=reinterpret_cast<const unsigned char*>(data);
        // UTF-8, no control characters, surrogates or line separators.
        for (std::size_t i=0;i<size;) {
            unsigned cp=p[i++];
            if (cp>=0x80) {
                if (cp<0xc2 || cp>0xf4) return false;
                const int n=cp<0xe0 ? 1 : cp<0xf0 ? 2 : 3;
                cp&=0x7f>>(n+1);
                for (int j=0;j<n;++j) {
                    if (i>=size || (p[i]&0xc0)!=0x80) return false;
                    cp=(cp<<6)|(p[i++]&0x3f);
                }
                if ((n==2 && cp<0x800) || (n==3 && cp<0x10000) ||
                    (cp>=0xd800 && cp<=0xdfff) || cp>0x10ffff) return false;
            }
            if (cp<32 || (cp>=127 && cp<=159) || cp==0x2028 || cp==0x2029) return false;
        }
        return true;
    }
    KeyboardText() = default;
    KeyboardText(const KeyboardText&) = delete;
    KeyboardText& operator=(const KeyboardText&) = delete;
    ~KeyboardText() {
        volatile char* data = value.data();
        for (std::size_t i=0; i<value.size(); ++i) data[i]=0;
    }
};

// Editing a frozen frame never sends input. A keyboard command requires a
// fresh, matching capture of the current client after the operator resumes.
struct PauseEdit {
    enum class Op { None, Open, Cancel, Screen, All, Clear, Older, Newer, Latest, Popup, Keyboard, Next, Value, DismissValue };
    Op op = Op::None;
    Action area;
    std::shared_ptr<KeyboardText> keyboard{};
    // Preserve another user rule if two visible rectangles coincide.
    BlockScope removeScope=BlockScope::None;
};

struct PauseResult {
    Image frame;
    std::vector<Outline> boxes;
    std::string message;
    bool saved = false;
    int position = 0; // Zero is the frozen current client, or newest capture if unavailable.
    int total = 1;
    std::string screenName{};
    int popupCount = 0;
    bool current = false;
    // A one-shot click can also be selected on the private pre-input image.
    bool nextAvailable = false;
    // Redraw on the original blank image. A fresh blank-form check is
    // mandatory before the edited batch may be typed.
    bool redraw = false;
    // A playback prompt describes one field on a frozen blank form.
    bool asking = false;
    int inputIndex = 0, inputTotal = 0;
    Action inputArea{};

};

// One handle per selected target. Only the owning worker may use it.
// Release on target change or host shutdown. No values are serialized.
struct TextInputs;
std::shared_ptr<TextInputs> makeTextInputs();

struct Hooks {
    std::function<Image()> capture;
    std::function<void(const Action&)> perform;
    std::function<std::string(const Image&, const std::function<bool()>&)> analyze;
    std::function<bool()> cancel, paused;
    std::function<void(const Status&)> publish;
    std::function<double()> speed;
    std::function<bool()> automatic;
    std::function<void(double)> setSpeed;
    // Optional second pass for an exhausted desktop screen.
    decltype(analyze) recheck;
    // Replaces the visible control map. An empty vector clears the previous screen.
    std::function<void(const std::vector<Outline>&)> outline;
    // Only confirmed loss of the original application, never a transient bounds failure.
    std::function<bool()> targetClosed;
    // Encode the masked RGB image for the local report, without touching the target.
    std::function<std::vector<unsigned char>(const Image&)> encodePng;
    // A confirmed minimized root is distinct from a closed root or a transient popup.
    std::function<bool()> targetMinimized;
    // Restore the verified root and return only when its window order is usable.
    std::function<void()> restoreTarget;
    // False after a repair. Discard stale coordinates and validate a fresh frame.
    std::function<bool()> prepareInput;
    // Once per report or analysis image, excluding internal stability probes.
    std::function<void()> onSnapshot;
    // Confirmed expansion of the selected root after a delivered tap. Never infer from coverage alone.
    std::function<bool()> targetMaximized;
    // Offer only for a confirmed out-of-frame result after a tap. Valid after run() returns.
    std::function<void(Review)> review;
    // Optional desktop editor. Capture is masked exactly like a normal frame.
    std::function<PauseEdit()> pauseRequest;
    std::function<void(PauseResult)> pauseResult;
    std::function<Image()> pauseCapture;
    // Optional worker-side RGB decoder for this run's own masked report images.
    std::function<Image(const std::vector<unsigned char>&)> decodePng{};
    CaptureDiagnostics* diagnostics=nullptr;
    std::function<void(const Action&,const std::string&)> typeText{};
    std::function<void()> pauseAfterText{};
    std::function<void(PauseResult)> askValue{};
    std::function<void()> resumeAfterValue{};
    std::shared_ptr<TextInputs> textInputs{};
};

// Desktop readers retain the legacyMask parameter for source compatibility only.
// Read just the two persisted totals for the selected desktop profile, without
// creating a run, decoding button patches, sending input or taking a capture.
struct LearningCounts { int screens=0, buttons=0; };
LearningCounts desktopLearning(const std::filesystem::path& root, const std::string& key,
                               int legacyMask, int width, int height, bool sized=false);

// Verified desktop QA transitions in this program and root size. No input or writes.
struct Scenario { std::string id, title, detail; };
std::vector<Scenario> scenarios(const std::filesystem::path& root, const std::string& key,
                                int legacyMask, int width, int height, bool sized=false);

// Read-only Windows matching. Use one inspector per selected executable.
// On a miss the result is empty. Never analyzes, sends input or creates files.
using ScreenInspector = std::function<bool(const Image&, std::vector<Outline>&)>;
ScreenInspector desktopInspector(const std::filesystem::path& root, const std::string& key, int legacyMask, bool sized=false);

// Local control map shared by tablet hosts.
std::vector<Action> navigationControls(const std::string& text);

// Synchronous. The calling worker owns capture and input for the entire session.
std::string describe(const std::string& name,const std::vector<Action>& nodes);
Status run(const Config&, const Hooks&);
}

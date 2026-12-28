#pragma once

#include <vector>
#include <filesystem>
#include <functional>
#include <string>

namespace BOSS::Automation {
// Derive the storage name from a verified executable path or Android package.
std::string programName(const std::string& path, bool desktop);
// K1QC only. An immutable logical key in basename.exe form. Never use this to open a window.
std::string desktopLearningKey(const std::string& path, const std::string& title);
// Resolve one direct child of the storage root. Reuse its original spelling.
std::filesystem::path programDirectory(const std::filesystem::path& root, const std::string& name, bool desktop);
// Move old data only on first use. An existing root, even an empty one, is authoritative.
void prepareStorage(const std::filesystem::path& root, const std::filesystem::path& legacy, bool desktop);
// Compatibility for other automation views still using a site-specific Runs directory.
void migrateStorage(const std::filesystem::path& root, bool desktop, const std::string& name = {});

// Rebuild the local map from the selected program's saved reports and screenshot paths.
bool refreshFlowMap(const std::filesystem::path& directory, bool desktop);

struct Image {
    int width=0, height=0;
    std::vector<unsigned char> rgb;
    // RGB and action coordinates belong to the active client. Zero defaults to its size.
    bool popup = false;
    int rootWidth = 0, rootHeight = 0;
    int popupDepth = 0; // Number of owner windows between the active client and the root, including the root.
};

// Optional, local-only desktop trace. The session and device share a single worker.
struct CaptureDiagnostics {
    std::string method;
    long long hostPid=0, hostHwnd=0, targetPid=0, targetHwnd=0;
    long long surface=0, lastInput=0;
    int width=0, height=0;
    Image uniform; // Only the first failed, masked, verified frame. Never used as model input.
    bool uniformSeen=false;
};

struct Action {
    std::string label, kind, risk, expected;
    int x = 0, y = 0, x2 = 0, y2 = 0;
    // Optional visible control in target-client pixels. Never changes input coordinates.
    int left = 0, top = 0, right = 0, bottom = 0;
};

enum class BlockScope { None, Screen, Program };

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
    int seconds = 15, mask = 0;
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

// The session worker freezes a local preview and accepts only client-relative
// rectangles from that preview while paused. Screen, All and Clear never send input.
struct PauseEdit {
    enum class Op { None, Open, Cancel, Screen, All, Clear, Older, Newer, Latest, Popup };
    Op op = Op::None;
    Action area;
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
};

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
};

// Read just the two persisted totals for the selected desktop profile, without
// creating a run, decoding button patches, sending input or taking a capture.
struct LearningCounts { int screens=0, buttons=0; };
LearningCounts desktopLearning(const std::filesystem::path& root, const std::string& key,
                               int mask, int width, int height);

// Verified desktop QA transitions in this program, root size and mask. No input or writes.
struct Scenario { std::string id, title, detail; };
std::vector<Scenario> scenarios(const std::filesystem::path& root, const std::string& key,
                                int mask, int width, int height);

// Read-only Windows matching. Use one inspector per selected executable and mask.
// On a miss the result is empty. Never analyzes, sends input or creates files.
using ScreenInspector = std::function<bool(const Image&, std::vector<Outline>&)>;
ScreenInspector desktopInspector(const std::filesystem::path& root, const std::string& key, int mask);

// Local control map shared by tablet hosts.
std::vector<Action> navigationControls(const std::string& text);

// Synchronous. The calling worker owns capture and input for the entire session.
std::string describe(const std::string& name,const std::vector<Action>& nodes);
Status run(const Config&, const Hooks&);
}

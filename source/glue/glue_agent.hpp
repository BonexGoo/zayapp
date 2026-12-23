#pragma once
#include <cstdlib>
#include <functional>
#include <memory>
#include "glue_text.hpp"
#include "glue_files_local.hpp"
#include <platform/boss_platform.hpp>
#include <service/boss_zaywidget.hpp>

// One widget owns one non-blocking Codex app-server v2 connection per request.
// The caller authorizes the DOM prefix and local images. OAuth stays in Codex.
namespace AgentClient {
using namespace BOSS;
using GlueText::quoted;

namespace F=LocalFiles;
// One process may initiate startup. Other widgets and app instances only
// probe the service. Commands have no widget, URL, path or prompt arguments.
class Launch {
    using Pipe=Platform::Pipe;
    using Socket=Platform::Socket;
    id_pipe guard=nullptr;
    String marker;
    bool attempted=false;
    String workDir, resultFile, serverArgs, progress, program, source, version;
    String ownerId;
    bool allowInstall=false;

    // Commands are fixed by the host. No client path, prompt, marker contents
    // or version text can become part of an executable command.
    static String windowsPrefix() {
        return R"cmd(/d /a /e:on /v:off /s /c "set "NoDefaultCurrentDirectoryInExePath=1"& set "CODEX_API_KEY="& set "OPENAI_API_KEY="& set "OPENAI_BASE_URL="& set "CODEX_AUTH_JSON="& set "CODEX_HOME=%LOCALAPPDATA%\ZayAgent\codex"& )cmd";
    }
    String probe(chars step,const String& body) {
        if(!F::write(marker,"pending"))return "AGENT_START_FAILED";
        progress=step;
        Platform::Popup::OpenProgramDialog("cmd.exe",windowsPrefix()+body+"\"",false,true,workDir);
        return {};
    }
    String checkHome() {
        const String out=">"+resultFile;
        return probe("HOME",R"cmd(if defined LOCALAPPDATA (md "%LOCALAPPDATA%\ZayAgent\codex" >nul 2>&1 & if exist "%LOCALAPPDATA%\ZayAgent\codex\." (echo homeok)cmd"+out+
            ") else (echo homeerror"+out+")) else (echo homeerror"+out+")");
    }
    String checkLocations() {
        const String out=">"+resultFile;
        // The official installer can complete after the app inherited PATH.
        // Avoid searching network PATH entries when a known install exists.
        return probe("LOCAL",R"cmd(if exist "%LOCALAPPDATA%\Programs\OpenAI\Codex\bin\codex.exe" (echo official)cmd"+out+
            R"cmd() else if exist "..\cli\codex.cmd" (echo private)cmd"+out+
            R"cmd() else if exist "%USERPROFILE%\.local\bin\codex.exe" (echo local)cmd"+out+
            R"cmd() else if exist "%APPDATA%\npm\codex.cmd" (echo npm)cmd"+out+
            ") else (echo fallback"+out+")");
    }
    String checkPath() {
        const String out=">"+resultFile;
        return probe("PATH","where.exe /q codex.exe >nul 2>nul & if errorlevel 1 ("
            "where.exe /q codex.cmd >nul 2>nul & if errorlevel 1 (echo missing"+out+
            ") else (echo shim"+out+")) else (echo exe"+out+")");
    }
    String installCli() {
        const String out=">"+resultFile;
        return probe("NPM","where.exe /q npm.cmd >nul 2>nul & if errorlevel 1 (echo nonpm"+out+
            ") else (call npm.cmd install --global --prefix ..\\cli --no-audit --no-fund @openai/codex"
            " & if errorlevel 1 (echo installerror"+out+") else (echo private"+out+"))");
    }
    String checkVersion(const String& kind) {
        if(kind=="official") {
            program=R"cmd("%LOCALAPPDATA%\Programs\OpenAI\Codex\bin\codex.exe")cmd";
            source="%LOCALAPPDATA%/Programs/OpenAI/Codex/bin/codex.exe";
        } else if(kind=="private") {
            program="call \"..\\cli\\codex.cmd\"";source="ZayAgent/cli/codex.cmd";
        } else if(kind=="local") {
            program=R"cmd("%USERPROFILE%\.local\bin\codex.exe")cmd";source="%USERPROFILE%/.local/bin/codex.exe";
        } else if(kind=="npm") {
            program=R"cmd(call "%APPDATA%\npm\codex.cmd")cmd";source="%APPDATA%/npm/codex.cmd";
        } else if(kind=="exe") {
            program="codex.exe";source="PATH / codex.exe";
        } else if(kind=="shim") {
            program="call codex.cmd";source="PATH / codex.cmd";
        } else return "AGENT_START_FAILED";
        const String out=">"+resultFile;
        return probe("VERSION",program+" --version "+out+".ver 2>nul & if errorlevel 1 (echo clierror"+out+
            ") else (echo verified"+out+")");
    }
    void readVersion() {
        // Only expose numeric version components. Never expose raw CLI output.
        const String path=marker+".ver";
        uint64 size=0;
        if(Platform::File::GetAttributes(WString::FromChars(path),&size)<0 || size>128)return;
        const auto line=F::read(path).Trim();
        for(sint32 i=0;i<line.Length() && version.Length()<24;++i) {
            const char c=line[i];
            if('0'<=c && c<='9')version+=c;
            else if(version.Length() && c=='.')version+=c;
            else if(version.Length())break;
        }
    }
    void startServer() {
        readVersion();
        progress="SPAWN";
        // A Session ends after each RPC sequence. Bind the server to the
        // actual application process instead, including Alt+F4 and crashes.
        // Neither a PID from a file nor a listening port conveys ownership.
        const bool shim=program.Left(5)=="call ";
        String target=shim?program.Offset(5):program;
        target.Replace("\"","");
        String cmd="-NoLogo -NoProfile -NonInteractive -Command \""
            "$ErrorActionPreference='Stop';$child=$null;$result='failed';"
            "$dir=(Get-Location).ProviderPath;"
            "$mark=[IO.Path]::GetFullPath([IO.Path]::Combine($dir,'"+resultFile+"'));"
            "try{"
            "$owner=[Diagnostics.Process]::GetProcessById("+ownerId+");"
            "$null=$owner.Handle;"
            "if($owner.HasExited -or $owner.StartTime -gt [Diagnostics.Process]::GetCurrentProcess().StartTime){exit 1};"
            "if([IO.File]::ReadAllText($mark).Trim() -ne 'verified'){exit 1};"
            "$env:NoDefaultCurrentDirectoryInExePath='1';"
            "$env:CODEX_API_KEY=$null;$env:OPENAI_API_KEY=$null;$env:OPENAI_BASE_URL=$null;$env:CODEX_AUTH_JSON=$null;"
            "$env:CODEX_HOME=$env:LOCALAPPDATA+'\\ZayAgent\\codex';"
            "$info=New-Object System.Diagnostics.ProcessStartInfo;"
            "$info.WorkingDirectory=$dir;$info.UseShellExecute=$false;$info.CreateNoWindow=$true;";
        if(shim) {
            // npm wrappers require CMD. Only a fixed, already probed path is
            // used. The native executable runs directly without a console.
            cmd+="$info.FileName=$env:SystemRoot+'\\System32\\cmd.exe';"
                "$info.Arguments='/d /e:on /v:off /s /c call '+[char]34+'"+target+"'+[char]34+'"+serverArgs+"';";
        } else {
            cmd+="$info.FileName=[Environment]::ExpandEnvironmentVariables('"+target+"');"
                "$info.Arguments='"+serverArgs.Offset(1)+"';";
        }
        cmd+="if($owner.HasExited){exit 1};"
            "$child=[Diagnostics.Process]::Start($info);"
            "$result='exited';"
            "if([IO.File]::Exists($mark)){[IO.File]::WriteAllText($mark,'starting')};"
            "while(-not $child.HasExited -and -not $owner.WaitForExit(300)){}"
            "}finally{"
            "if($null -ne $child -and -not $child.HasExited){"
            "try{& ($env:SystemRoot+'\\System32\\taskkill.exe') /PID $child.Id /T /F | Out-Null}"
            "finally{if(-not $child.WaitForExit(1000)){$child.Kill()}}"
            "};"
            "if([IO.File]::Exists($mark)){[IO.File]::WriteAllText($mark,$result)}"
            "}\"";
        Platform::Popup::OpenProgramDialog("powershell.exe",cmd,false,true,workDir);
    }

    //bx261221 Native-only mode. Reuse the same endpoint and launch policy.
    // No PATH lookup, file association, package installation or wrapper fallback.
    String startNative(const String& cli,const String& work,const String& options) {
#if BOSS_WINDOWS
        // OpenProgramDialog inherits the parent environment. Do not forward
        // API credentials or endpoint overrides to a ChatGPT login session.
        for(auto key:{"OPENAI_API_KEY","CODEX_API_KEY","OPENAI_BASE_URL","CODEX_AUTH_JSON"}) {
            const auto value=std::getenv(key);
            if(value && *value)return "AGENT_POLICY_MISMATCH";
        }
        auto folder=[](wchars key) {
            const auto value=_wgetenv(key);
            return value?String::FromWChars(value):String();
        };
        auto check=[&](const String& root,const String& relative,chars origin) {
            if(program.Length() || !root.Length())return;
            const auto candidate=F::join(root,relative,false);
            if(F::file(candidate)) {program=candidate;source=origin;}
        };
        auto vendor=[&](const String& root) {
#if defined(_M_ARM64) || defined(__aarch64__)
            const String package="codex-win32-arm64", target="aarch64-pc-windows-msvc";
#else
            const String package="codex-win32-x64", target="x86_64-pc-windows-msvc";
#endif
            const String base="node_modules/@openai/", path="/vendor/"+target+"/codex/codex.exe";
            check(root,base+"codex/"+base+package+path,"vendor");
            check(root,base+package+path,"vendor");
            check(root,base+"codex"+path,"vendor");
        };
        vendor(cli);
        check(folder(L"LOCALAPPDATA"),"Programs/OpenAI/Codex/bin/codex.exe","official");
        check(folder(L"USERPROFILE"),".local/bin/codex.exe","local");
        vendor(F::join(folder(L"APPDATA"),"npm",false));
        if(!program.Length())return "AGENT_MISSING";
        // The returned token identifies this exact child. Never close a
        // listener found on the port, or a process owned by another app.
        struct Owner {
            ublock handle=0;
            ~Owner() {if(handle)Platform::Popup::CloseProgramDialog(handle);}
        };
        static Owner owner;
        if(owner.handle)Platform::Popup::CloseProgramDialog(owner.handle);
        owner.handle=0;
        progress="SPAWN";
        Platform::Popup::OpenProgramDialog(program,options.Offset(1),false,true,work,&owner.handle);
        if(!owner.handle)return "AGENT_START_FAILED";
        return {};
#else
        return "AGENT_UNSUPPORTED";
#endif
    }

    static bool occupied(uint16 port) {
        const auto s=Socket::OpenForTCP();
        if(!s)return true;
        const bool taken=Socket::Connect(s,"127.0.0.1",port,45);
        Socket::Close(s,0);
        return taken;
    }
public:
    Launch()=default;
    Launch(const Launch&)=delete;
    Launch& operator=(const Launch&)=delete;
    ~Launch(){release();}
    void release() {
        if(resultFile.Length() && marker.Length() && F::file(marker))
            Platform::File::Remove(WString::FromChars(marker));
        workDir.Empty(); resultFile.Empty(); serverArgs.Empty(); progress.Empty(); ownerId.Empty();
        if(marker.Length() && F::file(marker+".ver"))
            Platform::File::Remove(WString::FromChars(marker+".ver"));
        program.Empty();source.Empty();version.Empty();allowInstall=false;
        if(guard) Pipe::Close(guard);
        guard=nullptr; marker.Empty(); attempted=false;
    }
    bool waiting() const {return attempted;}
    bool leader() const {return marker.Length()!=0 || program.Length()!=0;}
    const String& stage() const {return progress;}
    const String& location() const {return source;}
    const String& cliVersion() const {return version;}
    String failure(bool canLaunch) {
        if(!marker.Length() || !F::file(marker))return {};
        uint64 n=0;
        if(Platform::File::GetAttributes(WString::FromChars(marker),&n)<0 || n>32)return "AGENT_START_FAILED";
        const auto info=F::read(marker).Trim();
        if(info=="starting")progress="WS";
        if(canLaunch && resultFile.Length()) {
            if(progress=="HOME" && info=="homeok")return checkLocations();
            if(progress=="LOCAL") {
                if(info=="fallback")return checkPath();
                if(info=="official" || info=="private" || info=="local" || info=="npm")return checkVersion(info);
            }
            if(progress=="PATH") {
                if(info=="missing" && allowInstall)return installCli();
                if(info=="exe" || info=="shim")return checkVersion(info);
            }
            if(progress=="NPM" && info=="private")return checkVersion(info);
            if(progress=="VERSION" && info=="verified")startServer();
        }
        if(info=="missing")return "AGENT_MISSING";
        if(info=="nonpm")return "AGENT_NO_NPM";
        if(info=="installerror")return "AGENT_INSTALL_FAILED";
        if(info=="clierror")return "AGENT_CLI_FAILED";
        if(info=="exited")return "AGENT_SERVER_EXITED";
        if(info=="homeerror")return "AGENT_HOME_FAILED";
        if(info=="failed")return "AGENT_START_FAILED";
        return {};
    }
    String begin(uint16 port,bool install,bool direct) {
        if(attempted)return {};
        attempted=true;
        const String os=Platform::Utility::GetOSName();
        if(os!="WINDOWS" && os!="UBUNTU")return "AGENT_UNSUPPORTED";
        const auto digits=String::FromInteger(sint32(port));
        guard=Pipe::Open("ZayAgentBoot-"+digits);
        if(!guard||!Pipe::IsServer(guard)) {progress="PEER";return {};}
        if(occupied(port))return "AGENT_PORT_BUSY";
        const auto owner=Platform::Utility::GetProcessID();
        if(owner<=0)return "AGENT_START_FAILED";
        ownerId=String::FromInteger(owner);

        // All executable names, options and paths are host-defined. An empty
        // working directory keeps projects (including their .npmrc) out.
        const auto base=F::join(Platform::File::RootForData(),"zay-agent");
        if(!base.Length() || !F::make(base))return "AGENT_START_FAILED";
        const auto work=F::join(base,"empty"),cli=F::join(base,"cli");
        if(!F::make(work)||!F::make(cli)||!F::list(work).empty())return "AGENT_START_FAILED";
        const String options=" app-server --listen ws://127.0.0.1:"+digits+
            " --strict-config -c forced_login_method=chatgpt -c cli_auth_credentials_store=keyring"
            " -c history.persistence=none -c analytics.enabled=false -c project_doc_max_bytes=0"
            " -c sandbox_mode=read-only -c approval_policy=never -c web_search=disabled"
            " -c mcp_servers={} -c apps._default.enabled=false -c features.apps=false"
            " -c features.shell_tool=false -c features.shell_snapshot=false -c features.view_image=false"
            " -c features.multi_agent=false -c features.multi_agent_v2=false -c features.memories=false"
            " -c features.code_mode=false -c features.code_mode_host=false -c features.remote_plugin=false"
            " -c features.skill_mcp_dependency_install=false";
        if(direct)return startNative(cli,work,options);
        // A late exit of an earlier server must not modify a newer attempt.
        const String suffix=os=="WINDOWS"?"-"+String::FromInteger(sint64(Platform::Utility::CurrentTimeMsec())):String();
        const auto record="boot-"+digits+suffix+".txt";
        progress="SHELL";
        marker=F::join(base,record);
        if(!marker.Length())return "AGENT_START_FAILED";
        if(os=="WINDOWS") {
            workDir=work;
            resultFile="..\\"+record;
            serverArgs=options;
            allowInstall=install;
            return checkHome();
        } else {
            if(!F::write(marker,"pending"))return "AGENT_START_FAILED";
            const String out=" >../"+record;
            // Pin the owner's procfs entry. A reused PID must not keep an old
            // worker alive. Never pass this directory descriptor to the CLI.
            String cmd="-c 'case \"$PWD\" in */zay-agent/empty) ;; *) exit 1;; esac; "
                "unset CODEX_API_KEY OPENAI_API_KEY OPENAI_BASE_URL CODEX_AUTH_JSON; "
                "export PATH=\"$PWD/../cli/bin:$HOME/.local/bin:$PATH\"; "
                "export CODEX_HOME=\"$HOME/.local/share/ZayAgent/codex\"; ";
            cmd+="exec 9</proc/"+String::FromInteger(sint64(owner))+"; "
                "alive() { read -r stat 2>/dev/null </proc/self/fd/9/stat || return 1; "
                "case \"${stat##*) }\" in Z*|X*) return 1;; esac; }; alive || exit 1; ";
            cmd+="mkdir -p \"$CODEX_HOME\" || { echo failed"+out+"; exit 1; }; ";
            cmd+="if ! command -v codex >/dev/null 2>&1; then ";
            if(install)cmd+="command -v npm >/dev/null 2>&1 || { echo nonpm"+out+"; exit 1; }; "
                "npm install --global --prefix \"$PWD/../cli\" --no-audit --no-fund @openai/codex 9<&- || { echo installerror"+out+"; exit 1; }; ";
            else cmd+="echo missing"+out+"; exit 1; ";
            // Isolate this launch (including npm shims) in its own group. Do
            // not select processes by name, by port or by an on-disk PID.
            cmd+="fi; codex --version 9<&- >/dev/null 2>&1 || { echo clierror"+out+"; exit 1; }; "
                "alive || exit 1; echo starting"+out+"; /usr/bin/setsid codex"+options+" 9<&- & child=$!; "
                "stop() { trap \"\" HUP INT TERM; "
                "kill -TERM \"-$child\" 2>/dev/null || :; "
                "for i in 1 2 3 4 5; do kill -0 \"-$child\" 2>/dev/null || break; /bin/sleep 0.2; done; "
                "kill -KILL \"-$child\" 2>/dev/null || :; wait \"$child\" 2>/dev/null; exit 0; }; "
                "trap stop HUP INT TERM; "
                "while kill -0 \"$child\" 2>/dev/null; do /bin/sleep 0.25; alive || stop; done; "
                "alive && echo exited"+out+"; stop'";
            Platform::Popup::OpenProgramDialog("/bin/sh",cmd,false,true,work.Left(2)=="Q:"?work.Offset(2):work);
        }
        return {};
    }
};

class Session {
    using Socket=Platform::Socket;
    enum Phase { Idle, Opening, Init, Login, Logout, Account, Thread, Turn, SigningIn, Answer, Denying, Policy };
    Phase phase=Idle;
    id_socket socket=nullptr;
    uint64 deadline=0;
    String op, dom, input, loginId, threadId, turnId, answer;
    bool connected=false, polling=false;
    bool nativeOnly=false, completed=false;
    String response, failure;
    Launch launcher;
    uint16 port=0;
    uint64 probed=0, nextProbe=0, bootLimit=0, statusLimit=0;
    String state="checking", stage, cliSource, cliVersion, route, serverRoute, lastStep;
    uint64 started=0;
    sint32 seconds=-1;
    bool changed=false;
    void heartbeat(uint64 now) {
        const auto elapsed=sint32(now>=started?(now-started)/1000:0);
        if(elapsed==seconds)return;
        seconds=elapsed;
        ZayWidgetDOM::SetValue(dom+".seconds",String::FromInteger(seconds));
        changed=true;
    }

    void disconnect() {
        if(socket) Socket::Close(socket,0);
        socket=nullptr;
    }
    void connect() {
        disconnect();
        socket=Socket::OpenForWS(false,true);
        if(!socket)return finish("AGENT_OFFLINE");
        probed=Platform::Utility::CurrentTimeMsec();
        phase=Opening;
        Socket::ConnectAsync(socket,"ws://127.0.0.1:"+String::FromInteger(sint32(port)),0);
    }

    void close() {
        disconnect();
        launcher.release();
        probed=nextProbe=bootLimit=statusLimit=0;
        phase=Idle;
    }
    void update(const String& error="") {
        const bool ok=phase==Idle && !error.Length();
        changed=true;
        heartbeat(Platform::Utility::CurrentTimeMsec());
        if(stage!=lastStep) {
            auto& path=(stage=="WS" || stage=="INIT" || serverRoute.Length())?serverRoute:route;
            if(path.Length())path+=" > ";
            path+=stage;lastStep=stage;
        }
        ZayWidgetDOM::SetValue(dom+".route",GlueText::literal(route));
        ZayWidgetDOM::SetValue(dom+".serverRoute",GlueText::literal(serverRoute));
        ZayWidgetDOM::SetValue(dom+".source",GlueText::literal(cliSource));
        ZayWidgetDOM::SetValue(dom+".version",GlueText::literal(cliVersion));
        ZayWidgetDOM::SetValue(dom+".revision","5");
        ZayWidgetDOM::SetValue(dom+".port",String::FromInteger(sint32(port)));
        ZayWidgetDOM::SetValue(dom+".step",GlueText::literal(stage));
        ZayWidgetDOM::SetValue(dom+".state",GlueText::literal(state));
        ZayWidgetDOM::SetValue(dom+".connected",connected?"1":"0");
        ZayWidgetDOM::SetValue(dom+".ok",ok?"1":"0");
        ZayWidgetDOM::SetValue(dom+".error",GlueText::literal(error));
        ZayWidgetDOM::SetComment(dom+".error.raw",error);
        ZayWidgetDOM::SetComment(dom+".text",ok?answer:String());
        ZayWidgetDOM::SetValue(dom+".busy",phase==Idle?"0":"1");
    }
    void finish(const String& error="") {
        completed=true; failure=error; response=error.Length()?String():answer;
        if(error.Length()) {
            if(phase==Opening || phase==Init || phase==Policy || phase==Account || phase==SigningIn ||
                error=="AGENT_DISCONNECTED" || error=="AGENT_SEND_FAILED")connected=false;
            if(error=="AGENT_CANCELLED")state="cancelled";
            else if(error=="AGENT_SESSION_LOST")state="lost";
            else if(error=="AGENT_MISSING")state="missing";
            else if(error=="AGENT_NO_NPM")state="nonpm";
            else if(error=="AGENT_INSTALL_FAILED")state="installerror";
            else if(error=="AGENT_UNSUPPORTED")state="unsupported";
            else if(error=="AGENT_CLI_FAILED")state="clierror";
            else if(error=="AGENT_HOME_FAILED")state="homeerror";
            else if(error=="AGENT_SERVER_EXITED")state="exited";
            else if(error=="AGENT_START_FAILED")state="starterror";
            else if(error=="AGENT_PORT_BUSY")state="conflict";
            else if(error=="AGENT_TIMEOUT") {
                if(phase==Init) state="initwait";
                else if(phase==Policy) state="policywait";
                else if(phase==Account) state="accountwait";
                else if(phase==Opening && stage=="SHELL")state="shellwait";
                else if(phase==Opening && stage=="HOME")state="homewait";
                else if(phase==Opening && stage=="LOCAL")state="localwait";
                else if(phase==Opening && stage=="PATH")state="pathwait";
                else if(phase==Opening && stage=="VERSION")state="cliwait";
                else if(phase==Opening && stage=="SPAWN")state="spawnwait";
                else state="timeout";
            }
            else if(error=="AGENT_POLICY_MISMATCH" || phase==Policy)state="policyerror";
            else if(phase==Init)state="initerror";
            else if(phase==Account)state="accounterror";
            else if(error=="LOGIN_REQUIRED")state="ready";
            else state=connected?"online":"error";
        } else {state=connected?"online":"ready";stage="OK";}
        close();
        update(error);
        input.Empty(); answer.Empty(); loginId.Empty(); threadId.Empty(); turnId.Empty();
    }
    bool send(const String& packet) {
        const auto n=packet.Length();
        if(n<=4194304 && Socket::Send(socket,reinterpret_cast<bytes>((chars)packet),n,0,true)==n) return true;
        finish("AGENT_SEND_FAILED");
        return false;
    }
    void request(Phase id, chars method, const String& params="{}") {
        phase=id;
        if(id==Thread || id==Turn) {
            stage=id==Thread?"THREAD":"TURN";
            update();
        }
        if(id==Init || id==Policy || id==Account) {
            stage=id==Init?"INIT":id==Policy?"CONFIG":"ACCOUNT";
            state=id==Init?"handshake":id==Policy?"policy":"account";
            update();
        }
        deadline=Platform::Utility::CurrentTimeMsec()+((id==Init||id==Policy)?8000:60000);
        send("{\"id\":"+String::FromInteger(sint32(id))+",\"method\":\""+method+"\",\"params\":"+params+"}");
    }
    void account() { request(Account,"account/read",R"({"refreshToken":false})"); }

    static bool official(const String& url) {
        if(url.Length()>16384) return false;
        for(sint32 i=0;i<url.Length();++i)
            if(uint08(url[i])<=32 || uint08(url[i])>=127 || url[i]=='\\' || url[i]=='"' || url[i]=='#') return false;
        return url.Find(0,"https://auth.openai.com/oauth/authorize?")==0 ||
            url.Find(0,"https://auth.openai.com/api/accounts/authorize?")==0 ||
            url.Find(0,"https://chatgpt.com/oauth/authorize?")==0 ||
            url.Find(0,"https://chatgpt.com/auth/authorize?")==0;
    }
    // The platform renamed its system-browser entry point in newer SDKs.
    template<class U=Platform::Utility>
    static auto browse(chars url,int) -> decltype(U::OpenWebPageWithQuery(url,"tab"))
    { return U::OpenWebPageWithQuery(url,"tab"); }
    template<class P=Platform::Popup>
    static auto browse(chars url,long) -> decltype(P::WebBrowserDialog(url),bool())
    { P::WebBrowserDialog(url); return true; }

    void result(const Context& r) {
        switch(phase) {
        case Init: {
            // A listening port alone does not identify the desired service.
            if(!r("userAgent").GetText().Length() || !r("codexHome").GetText().Length() ||
                !r("platformFamily").GetText().Length() || !r("platformOs").GetText().Length())
                return finish("AGENT_PORT_BUSY");
            if(!send(R"({"method":"initialized","params":{}})")) return;
            request(Policy,"config/read",R"({"includeLayers":false})");
            break;
        }
        case Policy: {
            const auto& cfg=r("config");
            if(cfg("forced_login_method").GetText()!="chatgpt" || cfg("sandbox_mode").GetText()!="read-only" ||
                cfg("approval_policy").GetText()!="never" || cfg("web_search").GetText()!="disabled" ||
                cfg("project_doc_max_bytes").GetInt(-1)!=0)
                return finish("AGENT_POLICY_MISMATCH");
            launcher.release();
            if(op=="logout") request(Logout,"account/logout","null");
            else account();
            break;
        }
        case Login: {
            loginId=r("loginId").GetText();
            auto url=GlueText::decoded(r("authUrl").GetText());
            if(r("type").GetText()!="chatgpt" || !loginId.Length() || !official(url))
                return finish("INVALID_LOGIN_URL");
            phase=SigningIn;stage="OAUTH";update();
            deadline=Platform::Utility::CurrentTimeMsec()+600000;
            if(!browse(url,0)) finish("BROWSER_FAILED");
            break;
        }
        case Logout:
            connected=false;
            finish();
            break;
        case Account:
            connected=r("account")("type").GetText()=="chatgpt";
            if(op=="status" || op=="install") return finish();
            if(op=="login" && !connected && !loginId.Length()) {
                state="ready";update();
                return request(Login,"account/login/start",R"({"type":"chatgpt"})");
            }
            if(!connected) return finish("LOGIN_REQUIRED");
            if(op=="login") return finish();
            // Deny local reads in a per-thread profile. The legacy
            // sandboxPolicy.readOnly.access field is rejected at turn/start.
            request(Thread,"thread/start",
                R"({"modelProvider":"openai","ephemeral":true,"approvalPolicy":"never","permissions":"zayagent",)"
                R"("config":{"web_search":"disabled","project_doc_max_bytes":0,"mcp_servers":{},)"
                R"("permissions.zayagent.filesystem":{":root":"none"},"permissions.zayagent.network.enabled":false,)"
                R"("features.shell_tool":false,"features.apps":false,"features.view_image":false,)"
                R"("features.multi_agent":false,"features.multi_agent_v2":false,"features.code_mode":false}})");
            break;
        case Thread:
            threadId=r("thread")("id").GetText();
            if(!threadId.Length() || r("thread")("ephemeral").GetText()!="true" ||
                r("modelProvider").GetText()!="openai" || r("approvalPolicy").GetText()!="never" ||
                r("activePermissionProfile")("id").GetText()!="zayagent" ||
                r("sandbox")("type").GetText()!="readOnly" || r("sandbox")("networkAccess").GetText()!="false")
                return finish("AGENT_POLICY_MISMATCH");
            request(Turn,"turn/start","{\"threadId\":"+quoted(threadId)+
                R"(,"approvalPolicy":"never","permissions":"zayagent","input":)"
                +input+"}");
            break;
        case Turn:
            turnId=r("turn")("id").GetText();
            if(!turnId.Length()) return finish("INVALID_TURN");
            phase=Answer;
            deadline=Platform::Utility::CurrentTimeMsec()+900000;
            break;
        default: break;
        }
    }

    void deny(const Context& msg) {
        if(phase!=Answer) return finish("AGENT_TOOL_DENIED");
        auto method=msg("method").GetText();
        if(method=="item/commandExecution/requestApproval" || method=="item/fileChange/requestApproval") {
            String id=msg("id").GetText();
            if(id!=String::FromInteger(msg("id").GetInt(-1))) id=quoted(GlueText::decoded(id));
            if(!send("{\"id\":"+id+R"(,"result":{"decision":"decline"}})")) return;
        }
        // Allow a round trip for the interrupt before closing the WebSocket.
        request(Denying,"turn/interrupt","{\"threadId\":"+quoted(threadId)+",\"turnId\":"+quoted(turnId)+"}");
        deadline=Platform::Utility::CurrentTimeMsec()+3000;
    }
    void receive(const Context& msg) {
        auto method=msg("method").GetText();
        const auto& p=msg("params");
        if(phase==Denying) {
            if((!method.Length() && msg("id").GetInt(-1)==Denying) || method=="turn/completed")
                finish("AGENT_TOOL_DENIED");
            return;
        }
        if(!method.Length()) {
            if(msg("id").GetInt(-1)!=sint32(phase)) return;
            if(!msg("result").IsValid() || msg("error").IsValid()) {
                // A server message can contain paths, prompts or credentials.
                // Keep only the method we requested and a numeric RPC code.
                if(phase==Thread || phase==Turn) {
                    String reason=phase==Thread?"thread/start":"turn/start";
                    const auto code=msg("error")("code").GetInt(0);
                    reason+=code?" (RPC "+String::FromInteger(code)+")":String(" (invalid response)");
                    return finish(reason);
                }
                return finish("AGENT_REQUEST_FAILED");
            }
            return result(msg("result"));
        }
        // Never grant approvals, expose credentials or execute a server-supplied tool.
        if(msg("id").IsValid()) return deny(msg);
        if(phase==SigningIn && method=="account/login/completed" && p("loginId").GetText()==loginId) {
            if(p("success").GetText()!="true") return finish("LOGIN_FAILED");
            return account();
        }
        if(phase!=Answer || p("threadId").GetText()!=threadId) return;
        if(method=="turn/completed" && p("turn")("id").GetText()==turnId) {
            if(p("turn")("status").GetText()!="completed" || !answer.Trim().Length())
                return finish("GENERATION_FAILED");
            return finish();
        }
        if(p("turnId").GetText()!=turnId) return;
        const auto& item=p("item");
        auto type=item("type").GetText();
        if((method=="item/started" || method=="item/completed") &&
            type!="userMessage" && type!="agentMessage" && type!="reasoning" &&
            type!="plan" && type!="contextCompaction") return deny(msg);
        if(method=="item/completed" && type=="agentMessage") {
            auto part=item("phase").GetText();
            if(!part.Length() || part=="null" || part=="final_answer")
                answer=GlueText::decoded(item("text").GetText());
        }
    }

    void poll() {
        if(phase==Idle)return;
        const auto now=Platform::Utility::CurrentTimeMsec();
        if(phase==Opening || phase==Init || phase==Policy || phase==Account)
            heartbeat(now);
        // One end-to-end status budget, including WS, initialize, config and
        // account/read. Interactive sign-in, installation and generation have
        // separate limits and must not be cut off by this timer.
        if(statusLimit && now>=statusLimit && phase!=Opening)return finish("AGENT_TIMEOUT");
        if(phase==Opening) {
            if(launcher.waiting()) {
                const bool inTime=now<bootLimit && (!statusLimit || now<statusLimit);
                const auto failure=launcher.failure(inTime && (!socket || !Socket::IsConnected(socket)));
                if(stage!=launcher.stage()) {
                    stage=launcher.stage();
                    cliSource=launcher.location();cliVersion=launcher.cliVersion();
                    if(op!="install" && launcher.leader())
                        state=stage=="WS"?"listening":stage=="VERSION"?"versioncheck":"starting";
                    update();
                }
                if(failure.Length())return finish(failure);
                if(now>=bootLimit)return finish("AGENT_TIMEOUT");
            }
            if(statusLimit && now>=statusLimit)return finish("AGENT_TIMEOUT");
            if(!socket) {
                if(now>=nextProbe)connect();
                return;
            }
            if(!Socket::IsConnected(socket)) {
                // Allow the event loop to deliver the first connect result.
                if(now<probed+150 || (now<probed+1300 && Socket::RecvAvailable(socket)>=0))return;
                disconnect();
                if(!launcher.waiting()) {
                    if(op=="logout")return finish("AGENT_OFFLINE");
                    const auto error=launcher.begin(port,op=="install",nativeOnly);
                    if(error.Length())return finish(error);
                    bootLimit=now+(op=="install"?180000:20000);
                    stage=launcher.stage();
                    state=!launcher.leader()?"waiting":op=="install"?"installing":"starting";
                    update();
                }
                nextProbe=now+250;
                return;
            }
            String init=R"({"clientInfo":{"name":"zay_agent","title":"Zay Agent","version":"1.0.0"},"capabilities":{)";
            if(op=="generate")init+=R"("experimentalApi":true,)";
            init+=R"("optOutNotificationMethods":["item/agentMessage/delta",)"
                  R"("item/reasoning/textDelta","item/reasoning/summaryTextDelta"]}})";
            return request(Init,"initialize",init);
        }
        if(now>=deadline)return finish(phase==Denying?"AGENT_TOOL_DENIED":"AGENT_TIMEOUT");
        for(int i=0;socket && i<64;++i) {
            const auto n=Socket::RecvAvailable(socket);
            if(!n) return;
            if(n<0 || n>4194304) return finish("AGENT_DISCONNECTED");
            uint08s data;
            bool text=false;
            if(Socket::Recv(socket,data.AtDumpingAdded(n),n,0,nullptr,nullptr,&text)!=n || !text)
                return finish("AGENT_RECEIVE_FAILED");
            Context frame;
            if(!GlueText::load(frame,String(reinterpret_cast<chars>(&data[0]),n)))
                return finish("INVALID_AGENT_MESSAGE");
            receive(frame);
        }
    }
public:
    Session()=default;
    Session(const Session&)=delete;
    Session& operator=(const Session&)=delete;
    ~Session() { close(); }
    bool active() const { return phase!=Idle; }
    bool succeeded() const {return completed && !failure.Length();}
    bool signedIn() const {return connected;}
    String answerText() const {return response;}
    String lastError() const {return failure;}
    void cancel() {
        if(!nativeOnly || !active() || polling)return;
        if(phase==Answer)
            request(Denying,"turn/interrupt","{\"threadId\":"+quoted(threadId)+",\"turnId\":"+quoted(turnId)+"}");
        else if(phase==SigningIn)
            request(Denying,"account/login/cancel","{\"loginId\":"+quoted(loginId)+"}");
        if(active())finish("AGENT_CANCELLED");
    }
    bool advance() {
        if(!active() || polling) return false;
        struct Guard { bool& flag; ~Guard(){flag=false;} } guard{polling};
        polling=true;
        changed=false;
        const auto before=phase;
        const String previous=state;
        poll();
        return changed || before!=phase || previous!=state;
    }
    void reset() {
        close();
        nativeOnly=completed=false; response.Empty(); failure.Empty();
        connected=false;
        dom.Empty(); op.Empty(); input.Empty(); answer.Empty();
        loginId.Empty(); threadId.Empty(); turnId.Empty();
    }

    void call(const String& operation, const String& outputDom, const String& prompt=String(),
              const std::vector<String>& imagePaths={}, bool direct=false) {
        if(!outputDom.Length() || polling)return;
        if(operation=="poll" || operation=="cancel-status") {
            if(active() && dom==outputDom) {
                if(operation=="cancel-status") {
                    if(op=="status")finish("AGENT_CANCELLED");
                } else advance();
            } else if(ZayWidgetDOM::GetValue(outputDom+".busy").ToInteger()!=0) {
                // A widget can outlive its GLUE binding. Never leave an orphan
                // busy DOM waiting for a session which no longer owns it.
                ZayWidgetDOM::SetValue(outputDom+".state","'lost'");
                ZayWidgetDOM::SetValue(outputDom+".step","'SESSION'");
                ZayWidgetDOM::SetValue(outputDom+".revision","5");
                ZayWidgetDOM::SetValue(outputDom+".connected","0");
                ZayWidgetDOM::SetValue(outputDom+".ok","0");
                ZayWidgetDOM::SetValue(outputDom+".error","'AGENT_SESSION_LOST'");
                ZayWidgetDOM::SetComment(outputDom+".error.raw","AGENT_SESSION_LOST");
                ZayWidgetDOM::SetComment(outputDom+".text","");
                ZayWidgetDOM::SetValue(outputDom+".busy","0");
            }
            return;
        }
        if(phase!=Idle)return;
        nativeOnly=direct; completed=false; response.Empty(); failure.Empty();
        started=Platform::Utility::CurrentTimeMsec();
        stage="CHECK";seconds=-1;port=0;
        cliSource.Empty();cliVersion.Empty();route.Empty();serverRoute.Empty();lastStep.Empty();
        dom=outputDom; op=operation; if(op!="generate") connected=false;
        if(nativeOnly && op=="install")return finish("AGENT_UNSUPPORTED");
        if(op=="generate") {
            if(!prompt.Trim().Length()) return finish("EMPTY_PROMPT");
            input="[{\"type\":\"text\",\"text\":"+quoted(prompt)+"}";
            for(const auto& path:imagePaths) input+=",{\"type\":\"localImage\",\"path\":"+quoted(path)+"}";
            input+="]";
        } else if(op!="login" && op!="logout" && op!="status" && op!="install") return finish("INVALID_AGENT_OPERATION");
        String portText=Platform::Utility::GetLaunchParameter("agentport").Trim();
        if(!portText.Length()) portText="4500";
        if(portText.Length()>5) return finish("INVALID_AGENT_PORT");
        sint32 n=0;
        for(sint32 i=0;i<portText.Length();++i) {
            if(portText[i]<'0' || '9'<portText[i]) return finish("INVALID_AGENT_PORT");
            n=n*10+portText[i]-'0';
        }
        if(!n || n>65535) return finish("INVALID_AGENT_PORT");
        port=uint16(n);
        if(op=="status")statusLimit=started+20000;
        state="checking";
        connect();
        if(socket)update();
    }
};
using CaptureCall=std::function<bool(chars,std::shared_ptr<Session>)>;
} // namespace AgentClient

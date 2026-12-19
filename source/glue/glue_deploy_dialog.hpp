#pragma once
// bx261219. Included once by the native remote-site translation unit.
// Only the session and encrypted secret return to the host. No password DOM.
#ifdef _WIN32
#include <windows.h>
#include <string>
#include <vector>
#include <utility>
#ifdef _MSC_VER
#pragma comment(lib,"User32.lib")
#pragma comment(lib,"Gdi32.lib")
#endif

namespace BOSS::FileSystem {
namespace deploy_dialog {
enum Control {
    Title=100, Hint, HostLabel, Host, PortLabel, Port, UserLabel, User,
    PasswordLabel, Password, ParentLabel, Parent, FingerLabel, Finger, Error
};

static std::wstring wide(const std::string& value) {
    if(value.empty())return {};
    const int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,value.data(),int(value.size()),nullptr,0);
    if(!n)return {};
    std::wstring result(n,L'\0');
    MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,value.data(),int(value.size()),result.data(),n);
    return result;
}
struct PasswordBuffer {
    std::string bytes;
    ~PasswordBuffer(){ if(!bytes.empty())SecureZeroMemory(bytes.data(),bytes.size()); }
};
struct Form {
    RemoteSite& site;
    const bool sftp;
    const std::string& language;
    HWND window=nullptr;
    HFONT normal=nullptr, bold=nullptr;
    int dpi=96;

    ~Form(){ if(normal)DeleteObject(normal); if(bold)DeleteObject(bold); }
    const wchar_t* tr(const wchar_t* ko,const wchar_t* en,const wchar_t* ja) const {
        return language=="ja"?ja:language=="en"?en:ko;
    }
    int px(int unit) const { return MulDiv(unit,dpi,96); }
    HWND control(int id) const { return GetDlgItem(window,id); }
    bool add(int id,const wchar_t* text,DWORD style=0) const {
        const bool button=id==IDOK || id==IDCANCEL;
        const bool edit=id==Host || id==Port || id==User || id==Password || id==Parent || id==Finger;
        const DWORD base=WS_CHILD|WS_VISIBLE;
        const HWND child=CreateWindowExW(edit?WS_EX_CLIENTEDGE:0,
            edit?L"EDIT":button?L"BUTTON":L"STATIC",text,
            base|style|(edit?(WS_TABSTOP|ES_AUTOHSCROLL):button?WS_TABSTOP:SS_NOPREFIX),
            0,0,0,0,window,reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),GetModuleHandleW(nullptr),nullptr);
        if(!child)return false;
        if(edit)SendMessageW(child,EM_SETLIMITTEXT,4096,0);
        return true;
    }
    bool create() {
        SetWindowTextW(window,L"GenZay");
        const wchar_t* title=sftp?tr(L"SFTP 연결 정보",L"SFTP connection",L"SFTP 接続設定"):
                                  tr(L"FTP 연결 정보",L"FTP connection",L"FTP 接続設定");
        const wchar_t* hint=sftp?tr(L"서버 관리자가 제공한 SSH 호스트 키 지문을 입력하세요.",
            L"Use the SSH host key fingerprint from the server administrator.",
            L"サーバー管理者から取得した SSH ホスト鍵の指紋を入力してください。"):
            tr(L"FTP는 비밀번호와 파일을 암호화하지 않습니다. 가능하면 SFTP를 사용하세요.",
            L"FTP sends passwords and files unencrypted. Prefer SFTP if available.",
            L"FTP はパスワードとファイルを暗号化しません。可能なら SFTP をお使いください。");
        const wchar_t* pass=site.secret.empty()?tr(L"비밀번호",L"Password",L"パスワード"):
            tr(L"비밀번호    변경하지 않으려면 비워 두세요",L"Password    Leave blank to keep the current one",
               L"パスワード    変更しない場合は空欄のままにしてください");
        const auto port=site.port.empty()?(sftp?std::wstring(L"22"):std::wstring(L"21")):wide(site.port);
        return add(Title,title) && add(Hint,hint) &&
            add(HostLabel,tr(L"서버 주소",L"Server address",L"サーバーアドレス")) &&
            add(Host,wide(site.host).c_str()) &&
            add(PortLabel,tr(L"포트",L"Port",L"ポート")) && add(Port,port.c_str(),ES_NUMBER) &&
            add(UserLabel,tr(L"사용자 이름",L"Username",L"ユーザー名")) && add(User,wide(site.user).c_str()) &&
            add(PasswordLabel,pass) && add(Password,L"",ES_PASSWORD) &&
            add(ParentLabel,tr(L"배포 상위 폴더    프로젝트 ID가 자동으로 붙습니다",L"Remote parent folder    Project ID is appended",
                               L"公開先の親フォルダー    プロジェクト ID が追加されます")) &&
            add(Parent,site.parent.empty()?L"/":wide(site.parent).c_str()) &&
            (!sftp || (add(FingerLabel,tr(L"SSH 호스트 키 지문    예) ssh-ed25519 255 SHA256:…",L"SSH host key    e.g. ssh-ed25519 255 SHA256:…",
                                           L"SSH ホスト鍵の指紋    例) ssh-ed25519 255 SHA256:…")) && add(Finger,wide(site.fingerprint).c_str()))) &&
            add(Error,L"") && add(IDCANCEL,tr(L"취소",L"Cancel",L"キャンセル"),BS_PUSHBUTTON) &&
            add(IDOK,tr(L"저장",L"Save",L"保存"),BS_DEFPUSHBUTTON);
    }
    void layout(const RECT* suggested=nullptr) {
        const auto face=tr(L"Malgun Gothic",L"Segoe UI",L"Yu Gothic UI");
        auto makeFont=[&](int size,int weight){
            return CreateFontW(-px(size),0,0,0,weight,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,
                CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH|FF_DONTCARE,face);
        };
        const auto oldNormal=normal, oldBold=bold;
        normal=makeFont(14,FW_NORMAL);bold=makeFont(20,FW_BOLD);
        const int bottom=sftp?410:346;
        RECT bounds{};GetWindowRect(window,&bounds);
        RECT client{};GetClientRect(window,&client);
        const int width=px(536)+bounds.right-bounds.left-client.right;
        const int height=px(bottom+94)+bounds.bottom-bounds.top-client.bottom;
        const auto owner=GetWindow(window,GW_OWNER);
        if(suggested)bounds=*suggested;
        else if(owner)GetWindowRect(owner,&bounds);
        MONITORINFO mi{};mi.cbSize=sizeof(mi);
        if(GetMonitorInfoW(MonitorFromRect(&bounds,MONITOR_DEFAULTTONEAREST),&mi)) {
            auto& work=mi.rcWork;
            int x=(bounds.left+bounds.right-width)/2;
            int y=(bounds.top+bounds.bottom-height)/2;
            if(x+width>work.right)x=work.right-width;
            if(y+height>work.bottom)y=work.bottom-height;
            if(x<work.left)x=work.left;
            if(y<work.top)y=work.top;
            SetWindowPos(window,nullptr,x,y,width,height,SWP_NOACTIVATE|SWP_NOZORDER);
        } else SetWindowPos(window,nullptr,0,0,width,height,SWP_NOMOVE|SWP_NOACTIVATE|SWP_NOZORDER);
        auto place=[&](int id,int x,int y,int w,int h) {
            const HWND child=control(id);
            SendMessageW(child,WM_SETFONT,reinterpret_cast<WPARAM>(id==Title?bold:normal),FALSE);
            MoveWindow(child,px(x),px(y),px(w),px(h),TRUE);
        };
        place(Title,22,14,492,28);place(Hint,22,45,492,36);
        auto field=[&](int id,int x,int y,int w) {
            place(id-1,x,y,w,21);place(id,x,y+22,w,31);
            SendMessageW(control(id),EM_SETMARGINS,EC_LEFTMARGIN|EC_RIGHTMARGIN,MAKELPARAM(px(6),px(6)));
        };
        field(Host,22,83,382);field(Port,416,83,98);field(User,22,147,492);
        field(Password,22,211,492);field(Parent,22,275,492);
        if(sftp)field(Finger,22,339,492);
        place(Error,22,bottom-10,492,40);
        place(IDCANCEL,302,bottom+36,100,36);place(IDOK,414,bottom+36,100,36);
        if(oldNormal)DeleteObject(oldNormal);
        if(oldBold)DeleteObject(oldBold);
        InvalidateRect(window,nullptr,TRUE);
    }
    bool read(int id,std::string& utf8) const {
        const HWND edit=control(id);
        const int len=GetWindowTextLengthW(edit);
        if(!len){utf8.clear();return true;}
        struct Buffer {
            std::vector<wchar_t> w;
            ~Buffer(){ SecureZeroMemory(w.data(),w.size()*sizeof(wchar_t)); }
        } raw{std::vector<wchar_t>(len+1)};
        if(GetWindowTextW(edit,raw.w.data(),len+1)!=len)return false;
        int n=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,raw.w.data(),len,nullptr,0,nullptr,nullptr);
        if(n<=0)return false;
        utf8.resize(n);
        return WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,raw.w.data(),len,utf8.data(),n,nullptr,nullptr)==n;
    }
    void show(int id,const wchar_t* message) const {
        SetWindowTextW(control(Error),message);
        SendMessageW(window,WM_NEXTDLGCTL,reinterpret_cast<WPARAM>(control(id)),TRUE);
        SendMessageW(control(id),EM_SETSEL,0,-1);
    }
    void clearPassword() const {
        if(auto edit=control(Password)){
            SetWindowTextW(edit,L""); SendMessageW(edit,EM_EMPTYUNDOBUFFER,0,0);
        }
    }
    void save() {
        RemoteSite next{};
        PasswordBuffer password;
        if(!read(Host,next.host)||!read(Port,next.port)||!read(User,next.user)||
           !read(Parent,next.parent)||(sftp&&!read(Finger,next.fingerprint))||!read(Password,password.bytes)){
            show(Host,tr(L"입력한 문자를 확인하세요.",L"Check the characters in the form.",L"入力文字を確認してください。"));return;
        }
        const auto result=PrepareRemoteSite(next,site,password.bytes,sftp);
        if(result=="ok"){
            site=std::move(next);clearPassword();EndDialog(window,IDOK);return;
        }
        if(result=="host")show(Host,tr(L"도메인 또는 IP 주소를 입력하세요.",L"Enter a hostname or IP address.",L"ホスト名または IP アドレスを入力してください。"));
        else if(result=="port")show(Port,tr(L"포트 번호는 1~65535 사이로 입력하세요.",L"Enter a port from 1 to 65535.",L"ポートは 1～65535 で入力してください。"));
        else if(result=="user")show(User,tr(L"사용자 이름을 확인하세요.",L"Check the username.",L"ユーザー名を確認してください。"));
        else if(result=="password")show(Password,tr(L"이 연결에 사용할 비밀번호를 입력하세요.",L"Enter the password for this connection.",L"この接続のパスワードを入力してください。"));
        else if(result=="parent")show(Parent,tr(L"배포 폴더는 /로 시작하세요. 예) /www",L"Enter an absolute folder such as /www.",L"/www のような絶対パスを入力してください。"));
        else if(result=="fingerprint"&&sftp)show(Finger,tr(L"서버의 SHA-256 호스트 키 지문을 확인하세요.",L"Check the server's SHA-256 host key fingerprint.",L"サーバーの SHA-256 ホスト鍵の指紋を確認してください。"));
        else show(Password,tr(L"비밀번호를 보호할 수 없습니다. 다시 입력하세요.",L"Could not protect your password. Enter it again.",L"パスワードを保護できません。再入力してください。"));
    }
    static INT_PTR CALLBACK events(HWND w,UINT msg,WPARAM wp,LPARAM lp) noexcept {
        auto self=reinterpret_cast<Form*>(GetWindowLongPtrW(w,DWLP_USER));
        try {
            if(msg==WM_INITDIALOG){
                self=reinterpret_cast<Form*>(lp);self->window=w;
                SetWindowLongPtrW(w,DWLP_USER,lp);
                if(!self->create()){EndDialog(w,-1);return TRUE;}
                using DpiFn=UINT(WINAPI*)(HWND);
                const auto getDpi=reinterpret_cast<DpiFn>(GetProcAddress(GetModuleHandleW(L"user32.dll"),"GetDpiForWindow"));
                if(getDpi)self->dpi=int(getDpi(w));
                else if(auto dc=GetDC(w)){self->dpi=GetDeviceCaps(dc,LOGPIXELSX);ReleaseDC(w,dc);}
                if(self->dpi<48)self->dpi=96;
                self->layout();SendMessageW(w,DM_SETDEFID,IDOK,0);SetFocus(self->control(Host));
                SendMessageW(self->control(Host),EM_SETSEL,0,-1);return FALSE;
            }
            if(!self)return FALSE;
            if(msg==WM_COMMAND && LOWORD(wp)==IDOK){self->save();return TRUE;}
            if(msg==WM_CLOSE || (msg==WM_COMMAND && LOWORD(wp)==IDCANCEL)){
                self->clearPassword();EndDialog(w,IDCANCEL);return TRUE;
            }
            if(msg==WM_CTLCOLORDLG)return reinterpret_cast<INT_PTR>(GetStockObject(WHITE_BRUSH));
            if(msg==WM_CTLCOLORSTATIC){
                const int id=GetDlgCtrlID(reinterpret_cast<HWND>(lp));
                auto dc=reinterpret_cast<HDC>(wp);
                SetBkColor(dc,RGB(255,255,255));
                SetTextColor(dc,id==Error?RGB(176,45,18):id==Title?RGB(177,75,4):id==Hint?RGB(75,89,111):RGB(24,36,56));
                return reinterpret_cast<INT_PTR>(GetStockObject(WHITE_BRUSH));
            }
#ifdef WM_DPICHANGED
            if(msg==WM_DPICHANGED && int(HIWORD(wp))!=self->dpi && self->normal){
                self->dpi=HIWORD(wp);self->layout(reinterpret_cast<const RECT*>(lp));return TRUE;
            }
#endif
        } catch(...){EndDialog(w,-1);return TRUE;}
        return FALSE;
    }
};
} // namespace deploy_dialog

std::string EditRemoteSite(RemoteSite& site,bool sftp,const std::string& lang) {
    // An empty standard dialog template provides native keyboard traversal,
    // window ownership, Enter, Escape and the modal message loop.
    struct alignas(DWORD) Template {
        DLGTEMPLATE dlg;
        WORD menu,windowClass,title;
    } layout{};
    layout.dlg.style=WS_POPUP|WS_CAPTION|WS_SYSMENU|DS_MODALFRAME|DS_CENTER;
    layout.dlg.cx=240;layout.dlg.cy=180;
    deploy_dialog::Form form{site,sftp,lang};
    const auto result=DialogBoxIndirectParamW(GetModuleHandleW(nullptr),&layout.dlg,
        GetActiveWindow(),deploy_dialog::Form::events,reinterpret_cast<LPARAM>(&form));
    return result==IDOK?"ok":result==IDCANCEL?"cancel":"dialog";
}
} // namespace BOSS::FileSystem
#endif

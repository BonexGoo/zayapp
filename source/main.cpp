#include <boss.hpp>

#include <resource.hpp>
#include <platform/boss_platform.hpp>
#include <service/boss_zay.hpp>

#if BOSS_WINDOWS
    extern bool InitZayAppProtocol();
#endif
extern String gLastLocale;
extern sint32 gMinWindowWidth;
extern sint32 gMinWindowHeight;

bool PlatformInit()
{
    #if BOSS_WINDOWS
        // 관리자 재실행으로 생성된 새 프로세스만 이전 창의 PlatformQuit 저장을 기다린다.
        // 일반 실행과 Windows에서 직접 관리자 권한으로 실행한 경우는 여기에 들어오지 않는다.
        if(!String::Compare(Platform::Utility::GetArgument(1), "-zay-admin-restart")
            && Platform::Utility::GetProgramElevation() == 1)
        {
            const chars Previous = Platform::Utility::GetArgument(2);
            sint64 PreviousPID = 0;
            if(!Previous || !*Previous) return false;
            for(chars Digit = Previous; *Digit; ++Digit)
            {
                if(*Digit < '0' || '9' < *Digit) return false;
                PreviousPID = PreviousPID * 10 + (*Digit - '0');
                if(PreviousPID > 0xFFFFFFFFLL) return false;
            }
            if(!PreviousPID || !Platform::Utility::WaitForPreviousProgram(PreviousPID))
                return false;
        }
    #endif

    Asset::SetWebFilesIndex("zayapp_index.json", "zayapp_index_v1", "zayapp_deck.json");
    #if BOSS_GENERATE_ASSET
        if(Asset::RebuildForEmbedded())
            return false;
    #endif

    #if BOSS_WINDOWS
        // 잘못된 외부 실행 요청으로 저장된 마지막 사이트가 열리는 것을 막는다.
        if(!InitZayAppProtocol()) return false;
    #endif

    // 기존 assets-rem의 메인 설정을 새 경로로 한 번만 이관 (기존 파일은 보존)
    const String OldSettings = Platform::File::RootForAssetsRem() + "widget/main_settings.json";
    const String NewSettings = Platform::File::RootForAssetsRem() + "main/widget/main_settings.json";
    if(!Platform::File::Exist(NewSettings) && Platform::File::Exist(OldSettings))
    {
        const String SettingsJson = String::FromFile(OldSettings);
        if(0 < SettingsJson.Length())
            SettingsJson.ToAsset("main/widget/main_settings.json", true);
    }

    // 이전 사용자 캐시는 main/ 아래로 이관하고 원본 파일은 보존한다.
    const chars RuntimeFiles[] = {"windowinfo.json", "atlasinfo.json"};
    for(const auto RuntimeFile : RuntimeFiles)
    {
        const String OldPath = Platform::File::RootForAssetsRem() + RuntimeFile;
        const String NewAsset = String("main/") + RuntimeFile;
        const String NewPath = Platform::File::RootForAssetsRem() + NewAsset;
        if(!Platform::File::Exist(NewPath) && Platform::File::Exist(OldPath))
            String::FromFile(OldPath).ToAsset(NewAsset, true);
    }

    // 윈도우 불러오기
    String WindowInfoString = String::FromAsset("main/windowinfo.json");
    Context WindowInfo(ST_Json, SO_OnlyReference, WindowInfoString, WindowInfoString.Length());
    gLastLocale = WindowInfo("locale").GetText(Platform::Utility::GetLocaleBCP47());
    const sint32 ScreenID = WindowInfo("screen").GetInt(0);
    rect128 ScreenRect = {};
    Platform::Utility::GetScreenRect(ScreenRect, ScreenID);
    const sint32 ScreenWidth = ScreenRect.r - ScreenRect.l;
    const sint32 ScreenHeight = ScreenRect.b - ScreenRect.t;
    const sint32 WindowWidth = WindowInfo("w").GetInt(1600);
    const sint32 WindowHeight = WindowInfo("h").GetInt(980);
    const sint32 WindowX = Math::Clamp(WindowInfo("x").GetInt((ScreenWidth - WindowWidth) / 2), 0, ScreenWidth - WindowWidth);
    const sint32 WindowY = Math::Clamp(WindowInfo("y").GetInt((ScreenHeight - WindowHeight) / 2), 0, ScreenHeight - WindowHeight);
    Platform::SetWindowRect(ScreenRect.l + WindowX, ScreenRect.t + WindowY, WindowWidth, WindowHeight);

    // 아틀라스 자동업데이트
    R::SetAtlasDir("image");
    Platform::AddProcedure(PE_100MSEC,
        [](payload data)->void
        {
            if(R::IsAtlasUpdated())
            {
                R::RebuildAll();
                Context AtlasInfo;
                R::SaveAtlas(AtlasInfo);
                AtlasInfo.SaveJson().ToAsset("main/atlasinfo.json", true);
                Platform::UpdateAllViews();
            }
        });

    // 윈도우 설정
    Platform::InitForMDI(true);
    Platform::SetViewCreator(ZayView::Creator);
    // 창을 표시하기 전, ZayAppView의 CT_Create에서 실제 실행 대상의 제목과 아이콘을 정한다.
    Platform::SetWindowView("ZayAppView");
    return true;
}

void PlatformQuit()
{
    // 윈도우 저장하기
    const rect128 WindowRect = Platform::GetWindowRect(true);
    const sint32 ScreenID = Platform::Utility::GetScreenID(
        {(WindowRect.l + WindowRect.r) / 2, (WindowRect.t + WindowRect.b) / 2});
    rect128 ScreenRect = {};
    Platform::Utility::GetScreenRect(ScreenRect, ScreenID);
    Context WindowInfo;
    WindowInfo.At("locale").Set(gLastLocale);
    WindowInfo.At("screen").Set(String::FromInteger(ScreenID));
    WindowInfo.At("x").Set(String::FromInteger(WindowRect.l - ScreenRect.l));
    WindowInfo.At("y").Set(String::FromInteger(WindowRect.t - ScreenRect.t));
    WindowInfo.At("w").Set(String::FromInteger(WindowRect.r - WindowRect.l));
    WindowInfo.At("h").Set(String::FromInteger(WindowRect.b - WindowRect.t));
    WindowInfo.SaveJson().ToAsset("main/windowinfo.json", true);
}

void PlatformFree()
{
}

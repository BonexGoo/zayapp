# ZayApp 2.2.2 · Windows x64 설치 프로젝트

## 기존 솔루션에 적용

ZIP의 `project` 폴더를 기존 `zayapp\project` 폴더에 병합합니다. 솔루션과 MSI 프로젝트 파일은 같은 폴더에 있습니다. 별도의 솔루션을 열 필요가 없습니다.

| 파일 | 역할 |
|---|---|
| `zayapp.sln` | 기존 솔루션에 `zayapp_msi` 프로젝트와 빌드 순서를 추가했습니다. |
| `zayapp_msi.wixproj` | 버전, 출력 경로, 입력 파일 검사, WiX SDK를 설정합니다. |
| `zayapp_msi.wxs` | 설치 경로, 파일 목록, 재설치, 바로가기와 URL 등록을 정의합니다. |
| `zayapp.vcxproj`, `zayapp.vcxproj.filters` | 첨부 원본과 동일합니다. 로컬에서 수정한 파일이 있으면 기존 파일을 유지하세요. |

### Visual Studio에서 빌드

1. Visual Studio의 **확장 관리**에서 [HeatWave](https://www.firegiant.com/heatwave/)를 설치하고 Visual Studio를 다시 시작합니다. 기존 C++ 및 Qt 개발 환경을 사용합니다.
2. `project\zayapp.sln`을 열고 **Release | x64**를 선택합니다. 처음에는 NuGet에서 `WixToolset.Sdk 5.0.2`를 복원할 수 있어야 합니다.
3. **솔루션 빌드**를 누릅니다. `boss2d → zayapp → zayapp_msi` 순으로 진행합니다. 기존 앱의 CRT, QCefView, DLL 복사와 Qt 배포가 끝나면 MSI 프로젝트가 두 폴더의 파일을 수집합니다.
4. 결과 파일은 저장소 루트 기준 `msi\Release\ZayApp_2.2.2_x64.msi`입니다. CAB는 MSI에 포함됩니다.

다른 구성에서는 솔루션 빌드 시 MSI 작업을 건너뜁니다. 기존 C++ 프로젝트의 빌드 설정과 후처리 명령은 그대로입니다.

### 이미 배포용 실행 파일이 준비된 경우

Windows의 .NET SDK 환경에서 `project` 폴더를 열고 다음 명령을 사용하면 기존 산출물을 바로 패키징할 수 있습니다. 이 경로에서는 C++ 빌드와 Qt 배포를 호출하지 않습니다.

```powershell
dotnet build .\zayapp_msi.wixproj -c Release -p:Platform=x64
```

## 설치 내용

설치 범위는 PC 전체이며 관리자 권한 승인이 필요할 수 있습니다.

| 입력 또는 항목 | 설치 결과 |
|---|---|
| `..\assets\` | `C:\zayapp\assets\` |
| `..\bin_Release64\` | `C:\zayapp\bin_Release64\` |
| 공용 바탕화면 | `ZayApp.lnk` 한 개. 대상은 `zayapp.exe`이며 인수 없이 실행합니다. |
| 시작 위치 | `C:\zayapp\bin_Release64` |
| URL 스키마 | `zayapp://` |
| 앱 목록 아이콘 | 기존 `..\common\windows\main.ico`가 있으면 사용합니다. |

두 폴더 안의 파일을 하위 경로와 함께 수집합니다. 배포 전 로그, 테스트 설정, 인증 정보 등 배포 대상에서 빼야 할 파일이 섞여 있지 않은지 확인하세요. 파일이 없는 하위 폴더는 자동 수집 대상에서 빠집니다. 실행 파일 또는 assets 폴더가 없으면 빌드를 중단합니다. Qt의 `platforms\qwindows.dll`이 없으면 경고합니다.

## URL 스키마

설치 직후 웹 링크를 받을 수 있도록 `HKLM\Software\Classes\zayapp`과 설치 사용자의 `HKCU\Software\Classes\zayapp`에 다음 값을 씁니다. 기존 `BindUrlSchema` 형식과 같습니다.

| 키 | 값 이름 | REG_SZ 데이터 |
|---|---|---|
| `zayapp` | 기본값 | `URL:zayapp` |
| `zayapp` | `URL Protocol` | 빈 문자열 |
| `zayapp\DefaultIcon` | 기본값 | `"C:\zayapp\bin_Release64\zayapp.exe",0` |
| `zayapp\shell` | 기본값 | `open` |
| `zayapp\shell\open\command` | 기본값 | `"C:\zayapp\bin_Release64\zayapp.exe" {urlschema:zayapp} "%1"` |

설치 사용자의 기존 개발용 연결도 설치 경로로 바뀝니다. 이후 다른 경로의 개발용 EXE를 직접 실행하면 앱이 그 계정의 연결을 다시 바꿀 수 있습니다. 이때 설치본의 바탕화면 바로가기를 실행하면 앱이 설치 경로로 다시 등록합니다. 다른 계정에서 별도로 만든 사용자별 등록은 유지됩니다.

설치 후 일반 사용자 터미널에서 아래 명령으로 현재 계정에 적용되는 명령행을 확인합니다.

```powershell
reg.exe query "HKCR\zayapp\shell\open\command" /ve
```

실제 호출은 기존 웹 페이지의 앱 열기 버튼으로 확인합니다. 앱은 `zayapp://open/v1/…`의 요청 ID, 확인값, 인코딩된 페이지 주소를 검사하므로 단순히 `zayapp://test`를 열면 거부할 수 있습니다.

## 버전과 재설치

다음 릴리스에서는 `zayapp_msi.wixproj`의 **ZayVersion**만 변경하면 MSI 버전과 파일명이 함께 바뀝니다. 실행 파일 내부 버전은 기존 앱 프로젝트에서 관리합니다. 제품 계열을 식별하는 `UpgradeCode`와 디렉터리의 GUID는 그대로 유지합니다.

| 상황 | 처리 방식 |
|---|---|
| 2.2.2 → 2.2.3 | 이전 설치를 교체합니다. |
| 2.2.2 → 새로 빌드한 2.2.2 | 새 ProductCode로 기존 설치를 찾아 같은 버전도 교체합니다. |
| 2.2.3 → 2.2.2 | 낮은 버전으로 교체할 수 있습니다. |
| 같은 MSI 파일을 다시 실행 | 설치된 제품에 `REINSTALL=ALL`, `REINSTALLMODE=amus`를 적용해 파일, 레지스트리, 바로가기를 다시 설치합니다. |
| Windows 설정에서 제거 | 재설치 조건을 건너뛰고 MSI가 관리하는 파일과 바로가기, 등록값을 제거합니다. |

이 정책은 이 프로젝트와 동일한 UpgradeCode를 사용한 제품에 적용됩니다. 교체 전에 ZayApp을 종료하세요. 재설치할 때 패키지에 들어 있는 파일은 덮어씁니다. 실행 중 바뀌는 데이터는 같은 이름의 배포 파일과 분리해 두세요. 설치 폴더 전체를 재귀 삭제하는 동작은 없습니다.

## 검증 범위

첨부 솔루션의 프로젝트 연결, MSBuild 속성과 입력 검사, 샘플 파일 수집 및 WiX 중간 링크 결과를 확인했습니다. Linux 검증 환경에서는 Windows 상대 경로 검사에 별도 테스트 코드를 사용했습니다. ZIP에는 프로젝트와 안내서만 담았습니다. 실제 Windows MSI 생성, 설치, 재설치, 제거와 브라우저 호출은 실행하지 않았습니다.

[WiX의 버전 교체 설정](https://docs.firegiant.com/wix/schema/wxs/majorupgrade/) · [Windows Installer의 재설치 동작](https://learn.microsoft.com/en-us/windows/win32/msi/reinstallmode)

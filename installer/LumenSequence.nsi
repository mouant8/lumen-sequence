; NSIS Modern UI 2 installer script for Lumen Sequence
Unicode true
!include "MUI2.nsh"
!include "x64.nsh"
!include "FileFunc.nsh"
!include "StrFunc.nsh"
${StrStr}

!define APP_NAME "Lumen Sequence"
!define APP_VERSION "1.7.0"
!define APP_EXE "LumenSequence.exe"
!define APP_PUBLISHER "mouant8"
!define BUILD_DIR "..\build\Release"
!define UNINST_KEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\LumenSequence"

Name "${APP_NAME} ${APP_VERSION}"
OutFile "..\dist\LumenSequence-${APP_VERSION}-Setup.exe"
InstallDir "$PROGRAMFILES\Lumen Sequence"
InstallDirRegKey HKLM "${UNINST_KEY}" "InstallLocation"
RequestExecutionLevel admin
SetCompressor /SOLID lzma

VIProductVersion "1.7.0.0"
VIAddVersionKey "ProductName" "${APP_NAME}"
VIAddVersionKey "CompanyName" "${APP_PUBLISHER}"
VIAddVersionKey "FileDescription" "${APP_NAME} Installer"
VIAddVersionKey "FileVersion" "${APP_VERSION}"
VIAddVersionKey "ProductVersion" "${APP_VERSION}"
VIAddVersionKey "LegalCopyright" "MIT License - Built upon Layerbase Sequence Player"

!define MUI_ICON "..\res\app.ico"
!define MUI_UNICON "..\res\app.ico"
!define MUI_ABORTWARNING
!define MUI_FINISHPAGE_RUN "$INSTDIR\${APP_EXE}"
!define MUI_FINISHPAGE_RUN_TEXT "Launch ${APP_NAME}"

!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_LICENSE "..\LICENSE.txt"
!insertmacro MUI_PAGE_COMPONENTS
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH

!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES

!insertmacro MUI_LANGUAGE "English"

Section "${APP_NAME} (Required)" SecCore
  SectionIn RO
  SetOutPath "$INSTDIR"

  ; Wait briefly if LumenSequence.exe is still exiting during auto-update
  StrCpy $R0 0
  WaitExeUnlock:
    ClearErrors
    Delete "$INSTDIR\${APP_EXE}"
    IfErrors 0 +4
      IntOp $R0 $R0 + 1
      IntCmp $R0 20 +2 0 0
        Sleep 300
        Goto WaitExeUnlock

  File "${BUILD_DIR}\${APP_EXE}"
  File "${BUILD_DIR}\ffmpeg.exe"
  File "..\LICENSE.txt"
  File "..\LICENSE_IT.txt"
  File "..\FEATURES.md"
  File "..\res\THIRD_PARTY_NOTICES.txt"
  File "..\third_party\ffmpeg\FFMPEG_LICENSE.txt"
  File "..\third_party\ffmpeg\FFMPEG_README.txt"

  CreateDirectory "$SMPROGRAMS\${APP_NAME}"
  CreateShortCut "$SMPROGRAMS\${APP_NAME}\${APP_NAME}.lnk" "$INSTDIR\${APP_EXE}" "" "$INSTDIR\${APP_EXE}" 0
  CreateShortCut "$SMPROGRAMS\${APP_NAME}\Uninstall ${APP_NAME}.lnk" "$INSTDIR\Uninstall.exe" "" "$INSTDIR\Uninstall.exe" 0

  WriteUninstaller "$INSTDIR\Uninstall.exe"

  WriteRegStr HKLM "${UNINST_KEY}" "DisplayName" "${APP_NAME}"
  WriteRegStr HKLM "${UNINST_KEY}" "DisplayVersion" "${APP_VERSION}"
  WriteRegStr HKLM "${UNINST_KEY}" "Publisher" "${APP_PUBLISHER}"
  WriteRegStr HKLM "${UNINST_KEY}" "InstallLocation" "$INSTDIR"
  WriteRegStr HKLM "${UNINST_KEY}" "DisplayIcon" "$INSTDIR\${APP_EXE},0"
  WriteRegStr HKLM "${UNINST_KEY}" "UninstallString" '"$INSTDIR\Uninstall.exe"'
  WriteRegDWORD HKLM "${UNINST_KEY}" "NoModify" 1
  WriteRegDWORD HKLM "${UNINST_KEY}" "NoRepair" 1
SectionEnd

Section "Desktop Shortcut" SecDesktop
  CreateShortCut "$DESKTOP\${APP_NAME}.lnk" "$INSTDIR\${APP_EXE}" "" "$INSTDIR\${APP_EXE}" 0
SectionEnd

Section "Register Image Sequence File Associations" SecAssoc
  ExecWait '"$INSTDIR\${APP_EXE}" --register'
SectionEnd

!insertmacro MUI_FUNCTION_DESCRIPTION_BEGIN
  !insertmacro MUI_DESCRIPTION_TEXT ${SecCore} "Install Lumen Sequence, FFmpeg encoder, and OCIO/OpenEXR runtime."
  !insertmacro MUI_DESCRIPTION_TEXT ${SecDesktop} "Create a Lumen Sequence shortcut on the Desktop."
  !insertmacro MUI_DESCRIPTION_TEXT ${SecAssoc} "Register EXR, DPX, TIFF, PNG, HDR, TGA, and PSD formats in Windows Open With."
!insertmacro MUI_FUNCTION_DESCRIPTION_END

Var CmdParams
Var RelaunchFlag
Function .onInstSuccess
  ${If} ${Silent}
    ${GetParameters} $CmdParams
    ${StrStr} $RelaunchFlag $CmdParams "/R"
    ${If} $RelaunchFlag != ""
      Exec '"$INSTDIR\${APP_EXE}"'
    ${EndIf}
  ${EndIf}
FunctionEnd

Section "Uninstall"
  ExecWait '"$INSTDIR\${APP_EXE}" --unregister'

  Delete "$DESKTOP\${APP_NAME}.lnk"
  Delete "$SMPROGRAMS\${APP_NAME}\${APP_NAME}.lnk"
  Delete "$SMPROGRAMS\${APP_NAME}\Uninstall ${APP_NAME}.lnk"
  RMDir "$SMPROGRAMS\${APP_NAME}"

  Delete "$INSTDIR\${APP_EXE}"
  Delete "$INSTDIR\ffmpeg.exe"
  Delete "$INSTDIR\LICENSE.txt"
  Delete "$INSTDIR\LICENSE_IT.txt"
  Delete "$INSTDIR\FEATURES.md"
  Delete "$INSTDIR\THIRD_PARTY_NOTICES.txt"
  Delete "$INSTDIR\FFMPEG_LICENSE.txt"
  Delete "$INSTDIR\FFMPEG_README.txt"
  Delete "$INSTDIR\Uninstall.exe"
  RMDir "$INSTDIR"

  DeleteRegKey HKLM "${UNINST_KEY}"
SectionEnd

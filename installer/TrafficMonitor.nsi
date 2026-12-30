; TrafficMonitor Modified - NSIS Installer Script (Modern UI 2)
; Produces a lightweight single-file LZMA Setup.exe without bundling local config.ini.
;
; Build example:
;   makensis /DAPP_VERSION=1.86-modified /DARCH_LABEL=x64 /DFULL_BUILD=1 /DSRC_DIR=..\Bin\x64\Release /DOUT_FILE=TrafficMonitor_x64_Setup.exe TrafficMonitor.nsi

!ifndef APP_VERSION
  !define APP_VERSION "1.86"
!endif
!ifndef ARCH_LABEL
  !define ARCH_LABEL "x64"
!endif
!ifndef SRC_DIR
  !define SRC_DIR "..\Bin\x64\Release (lite)"
!endif
!ifndef OUT_FILE
  !define OUT_FILE "..\release-zips\TrafficMonitor_V${APP_VERSION}_${ARCH_LABEL}_Setup.exe"
!endif

!define APP_NAME "TrafficMonitor"
!define APP_DISPLAY_NAME "${APP_NAME} (${ARCH_LABEL})"
!define APP_EXE "TrafficMonitor.exe"
!define APP_PUBLISHER "TrafficMonitor Modified"
!define UNINST_KEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\${APP_NAME}_${ARCH_LABEL}"

Unicode True
SetCompressor /SOLID lzma

Name "${APP_DISPLAY_NAME}"
OutFile "${OUT_FILE}"
InstallDir "$LOCALAPPDATA\Programs\${APP_NAME}_${ARCH_LABEL}"
InstallDirRegKey HKCU "${UNINST_KEY}" "InstallLocation"
RequestExecutionLevel user

!include "MUI2.nsh"

!define MUI_ABORTWARNING
!define MUI_ICON "..\TrafficMonitor\res\TrafficMonitor.ico"
!define MUI_UNICON "..\TrafficMonitor\res\TrafficMonitor.ico"

; Finish page runs TrafficMonitor automatically if checked.
!define MUI_FINISHPAGE_RUN "$INSTDIR\${APP_EXE}"
!define MUI_FINISHPAGE_RUN_TEXT "Launch ${APP_DISPLAY_NAME}"

; Installer pages
!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH

; Uninstaller pages
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES

!insertmacro MUI_LANGUAGE "English"

Section "Install"
  ; Close running instance gracefully before overwriting binaries (built-in nsExec).
  nsExec::ExecToLog 'taskkill /IM ${APP_EXE} /F'
  Sleep 300

  SetOutPath "$INSTDIR"

  ; Core executable
  File "${SRC_DIR}\${APP_EXE}"

  ; Hardware monitor DLLs (Standard build only)
!ifdef FULL_BUILD
  File "${SRC_DIR}\OpenHardwareMonitorApi.dll"
  File "${SRC_DIR}\LibreHardwareMonitorLib.dll"
!endif

  ; Skins (exclude test assets)
  SetOutPath "$INSTDIR\skins"
  File /r /x "xml_test" "${SRC_DIR}\skins\*.*"

  ; Languages
  SetOutPath "$INSTDIR\language"
  File /r "${SRC_DIR}\language\*.*"

  SetOutPath "$INSTDIR"
  WriteUninstaller "$INSTDIR\Uninstall.exe"

  ; Start Menu shortcut (enables Windows Search discovery)
  CreateDirectory "$SMPROGRAMS\${APP_DISPLAY_NAME}"
  CreateShortCut "$SMPROGRAMS\${APP_DISPLAY_NAME}\${APP_DISPLAY_NAME}.lnk" "$INSTDIR\${APP_EXE}"
  CreateShortCut "$SMPROGRAMS\${APP_DISPLAY_NAME}\Uninstall ${APP_DISPLAY_NAME}.lnk" "$INSTDIR\Uninstall.exe"

  ; Register unique per-variant entry in Windows Settings > Installed apps (HKCU)
  WriteRegStr HKCU "${UNINST_KEY}" "DisplayName" "${APP_DISPLAY_NAME}"
  WriteRegStr HKCU "${UNINST_KEY}" "DisplayVersion" "${APP_VERSION}"
  WriteRegStr HKCU "${UNINST_KEY}" "Publisher" "${APP_PUBLISHER}"
  WriteRegStr HKCU "${UNINST_KEY}" "InstallLocation" "$INSTDIR"
  WriteRegStr HKCU "${UNINST_KEY}" "DisplayIcon" "$INSTDIR\${APP_EXE}"
  WriteRegStr HKCU "${UNINST_KEY}" "UninstallString" '"$INSTDIR\Uninstall.exe"'
  WriteRegDWORD HKCU "${UNINST_KEY}" "NoModify" 1
  WriteRegDWORD HKCU "${UNINST_KEY}" "NoRepair" 1
SectionEnd

Section "Uninstall"
  nsExec::ExecToLog 'taskkill /IM ${APP_EXE} /F'
  Sleep 300

  Delete "$INSTDIR\${APP_EXE}"
  Delete "$INSTDIR\OpenHardwareMonitorApi.dll"
  Delete "$INSTDIR\LibreHardwareMonitorLib.dll"
  Delete "$INSTDIR\Uninstall.exe"
  RMDir /r "$INSTDIR\skins"
  RMDir /r "$INSTDIR\language"
  RMDir "$INSTDIR"

  Delete "$SMPROGRAMS\${APP_DISPLAY_NAME}\${APP_DISPLAY_NAME}.lnk"
  Delete "$SMPROGRAMS\${APP_DISPLAY_NAME}\Uninstall ${APP_DISPLAY_NAME}.lnk"
  RMDir "$SMPROGRAMS\${APP_DISPLAY_NAME}"

  DeleteRegKey HKCU "${UNINST_KEY}"
SectionEnd

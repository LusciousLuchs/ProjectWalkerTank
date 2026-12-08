; Project Walker - the Windows installer (NSIS), ported from PolyGun's. Built by tools/make_installer.sh (and the release
; workflow) from the same files as the zip. It installs for the one Windows user, into their own programs folder, so no
; administrator prompt is needed and the game's self-updater can replace its files later. Players' own files (saved
; designs) live in Documents\OAB Foundry\Project Walker and are never touched by installing, updating or uninstalling.
;
;   makensis -DVERSION=0.1.0-alpha -DVERNUM=0.1.0.0 -DSTAGE=<folder with the game files> -DOUT=ProjectWalker-Setup.exe walker.nsi

Target amd64-unicode   ; (the game is 64-bit only)
!include "MUI2.nsh"

!ifndef VERSION
  !error "VERSION is required"
!endif
!ifndef STAGE
  !error "STAGE (the folder of game files) is required"
!endif
!ifndef OUT
  !define OUT "ProjectWalker-Setup.exe"
!endif

!define APP "ProjectWalker"   ; (folder and registry names: the updater looks for these)
!define NAME "Project Walker"
!define PUBLISHER "OAB Foundry"
!define UNINST_KEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\ProjectWalker"

Name "${NAME}"
OutFile "${OUT}"
InstallDir "$LOCALAPPDATA\Programs\${APP}"
InstallDirRegKey HKCU "${UNINST_KEY}" "InstallLocation"
RequestExecutionLevel user
SetCompressor /SOLID lzma
BrandingText "${PUBLISHER}"
VIProductVersion "${VERNUM}"
VIAddVersionKey "ProductName" "${NAME}"
VIAddVersionKey "CompanyName" "${PUBLISHER}"
VIAddVersionKey "FileDescription" "${NAME} installer"
VIAddVersionKey "FileVersion" "${VERSION}"
VIAddVersionKey "ProductVersion" "${VERSION}"
VIAddVersionKey "LegalCopyright" "Copyright (C) 2026 The One Armed Bandit"

!define MUI_ICON "${STAGE}\walker.ico"
!define MUI_UNICON "${STAGE}\walker.ico"
!define MUI_ABORTWARNING
!define MUI_WELCOMEPAGE_TITLE "Install ${NAME} ${VERSION}"
!define MUI_WELCOMEPAGE_TEXT "This puts ${NAME} on your computer with a Start menu entry.$\r$\n$\r$\nNo administrator rights are needed. The game keeps itself up to date after this.$\r$\n$\r$\nYour saved walker designs are kept in Documents\OAB Foundry\Project Walker: installing, updating or uninstalling never touches them."
!define MUI_FINISHPAGE_RUN "$INSTDIR\walker.exe"
!define MUI_FINISHPAGE_RUN_TEXT "Play ${NAME} now"

!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_COMPONENTS
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_LANGUAGE "English"

Section "${NAME} (required)" SecGame
  SectionIn RO
  SetOutPath "$INSTDIR"
  SetOverwrite on
  File "${STAGE}\walker.exe"
  File "${STAGE}\walker.ico"
  File "${STAGE}\README.md"
  File "${STAGE}\CHANGELOG.md"
  SetOutPath "$INSTDIR\licenses"
  File /r "${STAGE}\licenses\*.*"
  SetOutPath "$INSTDIR"
  Delete "$INSTDIR\walker.old.exe"

  CreateDirectory "$SMPROGRAMS\${PUBLISHER}"
  CreateShortcut "$SMPROGRAMS\${PUBLISHER}\${NAME}.lnk" "$INSTDIR\walker.exe" "" "$INSTDIR\walker.ico"
  CreateShortcut "$SMPROGRAMS\${PUBLISHER}\Uninstall ${NAME}.lnk" "$INSTDIR\uninstall.exe"

  WriteUninstaller "$INSTDIR\uninstall.exe"
  WriteRegStr HKCU "${UNINST_KEY}" "DisplayName" "${NAME}"
  WriteRegStr HKCU "${UNINST_KEY}" "DisplayVersion" "${VERSION}"
  WriteRegStr HKCU "${UNINST_KEY}" "Publisher" "${PUBLISHER}"
  WriteRegStr HKCU "${UNINST_KEY}" "DisplayIcon" "$INSTDIR\walker.ico"
  WriteRegStr HKCU "${UNINST_KEY}" "InstallLocation" "$INSTDIR"
  WriteRegStr HKCU "${UNINST_KEY}" "UninstallString" '"$INSTDIR\uninstall.exe"'
  WriteRegStr HKCU "${UNINST_KEY}" "QuietUninstallString" '"$INSTDIR\uninstall.exe" /S'
  WriteRegDWORD HKCU "${UNINST_KEY}" "NoModify" 1
  WriteRegDWORD HKCU "${UNINST_KEY}" "NoRepair" 1
  WriteRegDWORD HKCU "${UNINST_KEY}" "EstimatedSize" 8000
SectionEnd

Section "Desktop shortcut" SecDesktop
  CreateShortcut "$DESKTOP\${NAME}.lnk" "$INSTDIR\walker.exe" "" "$INSTDIR\walker.ico"
SectionEnd

!insertmacro MUI_FUNCTION_DESCRIPTION_BEGIN
  !insertmacro MUI_DESCRIPTION_TEXT ${SecGame} "The game itself and a Start menu entry."
  !insertmacro MUI_DESCRIPTION_TEXT ${SecDesktop} "A shortcut on your desktop."
!insertmacro MUI_FUNCTION_DESCRIPTION_END

Section "Uninstall"
  Delete "$INSTDIR\walker.exe"
  Delete "$INSTDIR\walker.old.exe"
  Delete "$INSTDIR\walker.ico"
  Delete "$INSTDIR\README.md"
  Delete "$INSTDIR\CHANGELOG.md"
  RMDir /r "$INSTDIR\licenses"
  Delete "$INSTDIR\uninstall.exe"
  RMDir "$INSTDIR"
  Delete "$SMPROGRAMS\${PUBLISHER}\${NAME}.lnk"
  Delete "$SMPROGRAMS\${PUBLISHER}\Uninstall ${NAME}.lnk"
  RMDir "$SMPROGRAMS\${PUBLISHER}"
  Delete "$DESKTOP\${NAME}.lnk"
  DeleteRegKey HKCU "${UNINST_KEY}"
SectionEnd

; Instalador do ButureArt para Windows (NSIS), no estilo do instalador do ButureBlocks:
; instala só para o usuário (sem pedir administrador), com seletor de idioma (português e inglês),
; logo, imagem lateral e desinstalador. Montado pelo release.yml:
;   makensis -DVERSION=0.1.0 -DAPPDIR=<pasta com o app e o Qt> -DLICENSEFILE=<LICENSE> -DOUTFILE=<saída.exe> installer.nsi
Unicode true
!include "MUI2.nsh"
!include "FileFunc.nsh"

!ifndef VERSION
  !define VERSION "0.0.0"
!endif
!ifndef OUTFILE
  !define OUTFILE "ButureArt_${VERSION}_x64-setup.exe"
!endif

Name "ButureArt"
OutFile "${OUTFILE}"
InstallDir "$LOCALAPPDATA\Programs\ButureArt"
InstallDirRegKey HKCU "Software\ButureArt" "InstallDir"
RequestExecutionLevel user
SetCompressor /SOLID lzma
BrandingText "ButureArt ${VERSION} · Pedro Buture"
VIProductVersion "${VERSION}.0"
VIAddVersionKey "ProductName" "ButureArt"
VIAddVersionKey "CompanyName" "Pedro Buture"
VIAddVersionKey "LegalCopyright" "Copyright (c) 2026 Pedro Buture"
VIAddVersionKey "FileDescription" "Instalador do ButureArt"
VIAddVersionKey "FileVersion" "${VERSION}"

!define UNINSTKEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\ButureArt"

!define MUI_ICON "butureart.ico"
!define MUI_UNICON "butureart.ico"
!define MUI_WELCOMEFINISHPAGE_BITMAP "sidebar.bmp"
!define MUI_UNWELCOMEFINISHPAGE_BITMAP "sidebar.bmp"
!define MUI_HEADERIMAGE
!define MUI_HEADERIMAGE_BITMAP "header.bmp"
!define MUI_HEADERIMAGE_UNBITMAP "header.bmp"
!define MUI_ABORTWARNING
!define MUI_LANGDLL_REGISTRY_ROOT "HKCU"
!define MUI_LANGDLL_REGISTRY_KEY "Software\ButureArt"
!define MUI_LANGDLL_REGISTRY_VALUENAME "Installer Language"

!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_LICENSE "${LICENSEFILE}"
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_INSTFILES
!define MUI_FINISHPAGE_RUN "$INSTDIR\butureart.exe"
!define MUI_FINISHPAGE_RUN_TEXT "$(RUN_TEXT)"
!define MUI_FINISHPAGE_TEXT "$(FINISH_TEXT)"
!insertmacro MUI_PAGE_FINISH

!insertmacro MUI_UNPAGE_WELCOME
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_UNPAGE_FINISH

!insertmacro MUI_LANGUAGE "PortugueseBR"
!insertmacro MUI_LANGUAGE "English"

LangString RUN_TEXT ${LANG_PORTUGUESEBR} "Abrir o ButureArt agora"
LangString RUN_TEXT ${LANG_ENGLISH} "Open ButureArt now"
LangString FINISH_TEXT ${LANG_PORTUGUESEBR} "O ButureArt foi instalado.$\r$\n$\r$\nSeus projetos ficam na pasta ButureArt do seu usuário.$\r$\n$\r$\nPara exportar GIF e vídeo, o app usa o ffmpeg. Se ainda não tiver, instale com: winget install Gyan.FFmpeg"
LangString FINISH_TEXT ${LANG_ENGLISH} "ButureArt was installed.$\r$\n$\r$\nYour projects live in the ButureArt folder of your user profile.$\r$\n$\r$\nTo export GIFs and video the app uses ffmpeg. If you do not have it yet, install it with: winget install Gyan.FFmpeg"
LangString UNINST_DATA ${LANG_PORTUGUESEBR} "Seus projetos na pasta ButureArt do seu usuário não foram apagados."
LangString UNINST_DATA ${LANG_ENGLISH} "Your projects in the ButureArt folder of your user profile were not deleted."

Function .onInit
  !insertmacro MUI_LANGDLL_DISPLAY
FunctionEnd

Function un.onInit
  !insertmacro MUI_UNGETLANGUAGE
FunctionEnd

Section "ButureArt"
  ; só apaga no desinstalar o que fica dentro de uma pasta chamada ButureArt (nunca uma pasta comum escolhida por engano)
  ${GetFileName} "$INSTDIR" $0
  StrCmp $0 "ButureArt" +2
    StrCpy $INSTDIR "$INSTDIR\ButureArt"

  SetOutPath "$INSTDIR"
  File /r "${APPDIR}\*.*"
  File "${LICENSEFILE}"
  WriteUninstaller "$INSTDIR\uninstall.exe"

  CreateShortcut "$SMPROGRAMS\ButureArt.lnk" "$INSTDIR\butureart.exe" "" "$INSTDIR\butureart.exe" 0
  CreateShortcut "$DESKTOP\ButureArt.lnk" "$INSTDIR\butureart.exe" "" "$INSTDIR\butureart.exe" 0

  WriteRegStr HKCU "Software\ButureArt" "InstallDir" "$INSTDIR"
  WriteRegStr HKCU "${UNINSTKEY}" "DisplayName" "ButureArt"
  WriteRegStr HKCU "${UNINSTKEY}" "DisplayVersion" "${VERSION}"
  WriteRegStr HKCU "${UNINSTKEY}" "Publisher" "Pedro Buture"
  WriteRegStr HKCU "${UNINSTKEY}" "DisplayIcon" "$INSTDIR\butureart.exe"
  WriteRegStr HKCU "${UNINSTKEY}" "InstallLocation" "$INSTDIR"
  WriteRegStr HKCU "${UNINSTKEY}" "UninstallString" '"$INSTDIR\uninstall.exe"'
  WriteRegStr HKCU "${UNINSTKEY}" "QuietUninstallString" '"$INSTDIR\uninstall.exe" /S'
  WriteRegStr HKCU "${UNINSTKEY}" "URLInfoAbout" "https://github.com/pedrobuture-ship-it/butureart-qt"
  WriteRegDWORD HKCU "${UNINSTKEY}" "NoModify" 1
  WriteRegDWORD HKCU "${UNINSTKEY}" "NoRepair" 1
  ${GetSize} "$INSTDIR" "/S=0K" $0 $1 $2
  IntFmt $0 "0x%08X" $0
  WriteRegDWORD HKCU "${UNINSTKEY}" "EstimatedSize" "$0"
SectionEnd

Section "Uninstall"
  Delete "$SMPROGRAMS\ButureArt.lnk"
  Delete "$DESKTOP\ButureArt.lnk"
  RMDir /r "$INSTDIR"
  DeleteRegKey HKCU "${UNINSTKEY}"
  DeleteRegKey HKCU "Software\ButureArt"
  MessageBox MB_ICONINFORMATION|MB_OK "$(UNINST_DATA)" /SD IDOK
SectionEnd

#ifndef K_UEFI_H
#define K_UEFI_H

#include <Uefi.h>
#include <Base.h>
#include <Library/BaseLib.h>
#include <Library/BaseMemoryLib.h>
#include <Library/MemoryAllocationLib.h>
#include <Library/PrintLib.h>
#include <Library/UefiLib.h>
#include <Library/UefiBootServicesTableLib.h>
#include <Library/UefiRuntimeServicesTableLib.h>
#include <Library/DevicePathLib.h>
#include <Library/DebugLib.h>
#include <Library/TimerLib.h>
#include <Protocol/GraphicsOutput.h>
#include <Protocol/SimplePointer.h>
#include <Protocol/AbsolutePointer.h>
#include <Protocol/SimpleTextIn.h>
#include <Protocol/SimpleTextOut.h>
#include <Protocol/SimpleFileSystem.h>
#include <Protocol/BlockIo.h>
#include <Protocol/DiskIo.h>
#include <Protocol/PciIo.h>
#include <Protocol/DevicePath.h>
#include <Protocol/DevicePathToText.h>
#include <Protocol/LoadedImage.h>
#include <Protocol/SimpleNetwork.h>
#include <Protocol/UsbIo.h>
#include <Protocol/Tcg2Protocol.h>
#include <Guid/GlobalVariable.h>
#include <Guid/FileInfo.h>
#include <Guid/FileSystemInfo.h>
#include <Guid/Acpi.h>
#include <Guid/SmBios.h>
#include <Guid/Tcg2PhysicalPresenceData.h>
#include <IndustryStandard/Pci22.h>
#include <IndustryStandard/SmBios.h>

#define K_UEFI_NAME             L"K-UEFI"
#define K_UEFI_VERSION          L"1.1.0"
#define K_UEFI_BUILD            L"Aurora"
#define K_UEFI_VARIABLE         L"KUefiSettings"
#define K_UEFI_LOG_LINES        256
#define K_UEFI_LOG_WIDTH        192
#define K_UEFI_MAX_PATH         512
#define K_UEFI_HISTORY          24
#define K_UEFI_COMMAND_WIDTH    512
#define K_UEFI_THEME_COUNT      6
#define K_UEFI_GUI_PAGES        11
#define K_UEFI_SETTINGS_SIG     0x4B554546
#define K_UEFI_SETTINGS_VERSION 4

#define KU_ARRAY_SIZE(a)        (sizeof(a) / sizeof((a)[0]))
#define KU_RGB(r,g,b)           (0xFF000000u | ((UINT32)(r) << 16) | ((UINT32)(g) << 8) | (UINT32)(b))

typedef enum {
  KuModeTui = 0,
  KuModeGui = 1
} KU_UI_MODE;

typedef enum {
  KuActionNone = 0,
  KuActionBack,
  KuActionConsole,
  KuActionGui,
  KuActionExit
} KU_ACTION;

typedef struct {
  UINT32 Signature;
  UINT32 Version;
  UINT32 DefaultMode;
  UINT32 Theme;
  UINT32 MouseSpeed;
  UINT32 FontScale;
  UINT32 CursorStyle;
  UINT32 SafeMode;
  UINT32 ConfirmWrites;
  UINT32 ShowScanlines;
  UINT32 Animations;
  UINT32 VerboseLog;
  UINT32 AutoSave;
  UINT32 ShowGrid;
  UINT32 PointerMode;
  UINT32 HighContrast;
  UINT32 CompactSidebar;
} KU_SETTINGS;

typedef struct {
  UINT32 Background;
  UINT32 Panel;
  UINT32 PanelAlt;
  UINT32 Text;
  UINT32 Muted;
  UINT32 Accent;
  UINT32 Accent2;
  UINT32 Good;
  UINT32 Warn;
  UINT32 Bad;
  UINT32 Border;
  CHAR16 *Name;
} KU_THEME;

typedef struct {
  CHAR16 *Title;
  CHAR16 *Hint;
  UINTN Id;
} KU_MENU_ITEM;

typedef struct {
  EFI_HANDLE ImageHandle;
  EFI_GRAPHICS_OUTPUT_PROTOCOL *Gop;
  EFI_SIMPLE_POINTER_PROTOCOL *Pointer;
  EFI_ABSOLUTE_POINTER_PROTOCOL *AbsPointer;
  KU_SETTINGS Settings;
  UINTN MouseX;
  UINTN MouseY;
  UINTN FsIndex;
  CHAR16 Cwd[K_UEFI_MAX_PATH];
  BOOLEAN Running;
  BOOLEAN TextMode;
  UINTN StartTicks;
} KU_APP;

extern KU_APP gKU;
extern EFI_GUID gKUefiVendorGuid;
extern CHAR16 gKULog[K_UEFI_LOG_LINES][K_UEFI_LOG_WIDTH];
extern UINTN gKULogCount;
extern CONST KU_THEME gKUThemes[K_UEFI_THEME_COUNT];

/* Core */
EFI_STATUS KUInitialize(EFI_HANDLE ImageHandle);
VOID KULoadDefaults(VOID);
EFI_STATUS KULoadSettings(VOID);
EFI_STATUS KUSaveSettings(VOID);
VOID EFIAPI KULog(CONST CHAR16 *Format, ...);
VOID KUShowLog(VOID);
EFI_STATUS KUSaveLog(VOID);
INTN KUStriCmp(CONST CHAR16 *A, CONST CHAR16 *B);
INTN KUStrniCmp(CONST CHAR16 *A, CONST CHAR16 *B, UINTN Length);
BOOLEAN KUStrContains(CONST CHAR16 *Text, CONST CHAR16 *Needle);
UINT64 KUParseNumber(CONST CHAR16 *Text, EFI_STATUS *Status);
CHAR16 *KUSkipSpaces(CHAR16 *Text);
VOID KUTrim(CHAR16 *Text);
CONST CHAR16 *KUBoolean(UINTN Value);
EFI_STATUS KUConfirm(CONST CHAR16 *Prompt);
EFI_STATUS KUReadLine(CONST CHAR16 *Prompt, CHAR16 *Buffer, UINTN BufferSize);
VOID KUStatusLine(EFI_STATUS Status);
VOID KUPause(VOID);
EFI_INPUT_KEY KUGetKey(VOID);
VOID KUFlushKeys(VOID);
VOID KUHeader(CONST CHAR16 *Title, CONST CHAR16 *Subtitle);
VOID KUFormatSize(UINT64 Bytes, CHAR16 *Out, UINTN OutSize);
UINT64 KUMemoryTotal(VOID);
UINTN KUProtocolCount(EFI_GUID *Protocol);
EFI_STATUS KUGetFsHandle(UINTN Index, EFI_HANDLE *Handle);
EFI_STATUS KUOpenRoot(UINTN Index, EFI_FILE_PROTOCOL **Root);
EFI_STATUS KUResolvePath(CONST CHAR16 *Input, CHAR16 *Output, UINTN OutputSize);

/* Hardware and firmware information */
VOID KUSystemSummary(VOID);
VOID KUFirmwareInfo(VOID);
VOID KUCpuInfo(VOID);
VOID KUMemoryInfo(VOID);
VOID KUMemoryMap(VOID);
VOID KUPciList(VOID);
VOID KUBlockList(VOID);
VOID KUNetworkList(VOID);
VOID KUUsbList(VOID);
VOID KUGopInfo(VOID);
VOID KUInputInfo(VOID);
VOID KUSecurityInfo(VOID);
VOID KUTpmInfo(VOID);
VOID KUConfigurationTables(VOID);
VOID KUDeviceSummary(VOID);
EFI_STATUS KUSetGopMode(UINTN Mode);
EFI_STATUS KUDiagnosticReadTest(UINTN DiskIndex, UINTN BlockCount);
EFI_STATUS KUMemoryBenchmark(VOID);
EFI_STATUS KUScreenshot(VOID);

/* Boot manager */
VOID KUBootList(VOID);
EFI_STATUS KUBootSetNext(UINT16 Entry);
EFI_STATUS KUBootClearNext(VOID);
EFI_STATUS KUBootDelete(UINT16 Entry);
EFI_STATUS KUBootMove(UINT16 Entry, BOOLEAN Up);
EFI_STATUS KUBootLaunch(UINT16 Entry);
EFI_STATUS KUBootAdd(CONST CHAR16 *Description, UINTN FsIndex, CONST CHAR16 *Path);
EFI_STATUS KUBootSetTimeout(UINT16 Seconds);
VOID KUBootInteractive(VOID);

/* Files and variables */
VOID KUVolumeList(VOID);
EFI_STATUS KUListDirectory(CONST CHAR16 *Path);
EFI_STATUS KUReadTextFile(CONST CHAR16 *Path, BOOLEAN Hex);
EFI_STATUS KUWriteTextFile(CONST CHAR16 *Path, CONST CHAR16 *Text, BOOLEAN Append);
EFI_STATUS KUDeletePath(CONST CHAR16 *Path);
EFI_STATUS KUMakeDirectory(CONST CHAR16 *Path);
EFI_STATUS KUCopyFile(CONST CHAR16 *Source, CONST CHAR16 *Destination);
EFI_STATUS KUMoveFile(CONST CHAR16 *Source, CONST CHAR16 *Destination);
VOID KUVariableList(CONST CHAR16 *Filter);
EFI_STATUS KUShowVariable(CONST CHAR16 *Name);
EFI_STATUS KUSetPrivateVariable(CONST CHAR16 *Name, CONST CHAR16 *HexData);
EFI_STATUS KUDeletePrivateVariable(CONST CHAR16 *Name);
EFI_STATUS KUSetRtc(EFI_TIME *Time);
VOID KUPrintTime(VOID);

/* Console */
EFI_STATUS KUExecuteCommand(CHAR16 *Line);
VOID KUConsole(VOID);
VOID KUCommandHelp(CONST CHAR16 *Topic);

/* TUI */
VOID KUTui(VOID);
UINTN KURunMenu(CONST CHAR16 *Title, CONST CHAR16 *Subtitle, CONST KU_MENU_ITEM *Items, UINTN Count);

/* GUI */
EFI_STATUS KUGui(VOID);
VOID KUGuiDrawText(UINTN X, UINTN Y, CONST CHAR16 *Text, UINT32 Color, UINTN Scale);
VOID EFIAPI KUGuiFormatText(UINTN X, UINTN Y, UINT32 Color, UINTN Scale, CONST CHAR16 *Format, ...);

#endif

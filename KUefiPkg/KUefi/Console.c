#include <KUefi.h>

STATIC CHAR16 mHistory[K_UEFI_HISTORY][K_UEFI_COMMAND_WIDTH];
STATIC UINTN mHistoryCount;
STATIC BOOLEAN mConsoleExit;

typedef struct {
  CHAR16 *Name;
  CHAR16 *Syntax;
  CHAR16 *Description;
} KU_COMMAND_HELP;

STATIC CONST KU_COMMAND_HELP mHelp[] = {
  { L"help",       L"help [command]", L"Command help; HELP ALL lists everything" },
  { L"status",     L"status", L"Live system overview" },
  { L"sysinfo",    L"sysinfo", L"Alias of STATUS" },
  { L"firmware",   L"firmware", L"Firmware vendor and UEFI revision" },
  { L"cpu",        L"cpu", L"CPUID identification and features" },
  { L"mem",        L"mem", L"Memory summary and allocation test" },
  { L"memmap",     L"memmap", L"Complete UEFI memory map" },
  { L"memtest",    L"memtest", L"Nondestructive 16 MiB memory benchmark" },
  { L"pci",        L"pci", L"Enumerate PCI configuration space" },
  { L"devices",    L"devices", L"Count active UEFI device protocols" },
  { L"blk",        L"blk", L"List Block I/O devices" },
  { L"net",        L"net", L"List Simple Network interfaces" },
  { L"usb",        L"usb", L"USB and pointer protocol summary" },
  { L"gop",        L"gop", L"List graphics modes and framebuffer" },
  { L"gopmode",    L"gopmode N", L"Set a real GOP mode" },
  { L"input",      L"input", L"Keyboard and mouse capabilities" },
  { L"tables",     L"tables", L"ACPI, SMBIOS and other config tables" },
  { L"secure",     L"secure", L"Secure Boot state and key presence" },
  { L"tpm",        L"tpm", L"TCG2 capability information" },
  { L"time",       L"time", L"Read the virtual RTC" },
  { L"settime",    L"settime Y M D h m s", L"Set the virtual RTC" },
  { L"bootlist",   L"bootlist", L"Read BootOrder and Boot#### options" },
  { L"bootnext",   L"bootnext HEX", L"Set the next one-shot boot option" },
  { L"bootclear",  L"bootclear", L"Delete BootNext" },
  { L"bootdel",    L"bootdel HEX", L"Delete a boot option; safe mode off" },
  { L"bootup",     L"bootup HEX", L"Move a boot option up" },
  { L"bootdown",   L"bootdown HEX", L"Move a boot option down" },
  { L"bootlaunch", L"bootlaunch HEX", L"Load and start a boot option" },
  { L"bootadd",    L"bootadd NAME PATH", L"Create a persistent Boot#### option" },
  { L"boottimeout",L"boottimeout N", L"Set OVMF boot timeout" },
  { L"run",        L"run PATH", L"Load and start an EFI application" },
  { L"aurora",     L"aurora", L"Boot the included AuroraOS Linux system" },
  { L"vol",        L"vol", L"List filesystems and free space" },
  { L"use",        L"use N", L"Select current filesystem fsN:" },
  { L"pwd",        L"pwd", L"Show current filesystem and directory" },
  { L"cd",         L"cd PATH", L"Change current directory" },
  { L"ls",         L"ls [PATH]", L"List a real directory" },
  { L"cat",        L"cat PATH", L"Read a text file, up to 1 MiB" },
  { L"hex",        L"hex PATH", L"Hex dump a file, up to 1 MiB" },
  { L"write",      L"write PATH TEXT", L"Write ASCII text to a file" },
  { L"append",     L"append PATH TEXT", L"Append ASCII text to a file" },
  { L"touch",      L"touch PATH", L"Create an empty file" },
  { L"mkdir",      L"mkdir PATH", L"Create a directory tree" },
  { L"cp",         L"cp SRC DST", L"Copy a file, up to 64 MiB" },
  { L"mv",         L"mv SRC DST", L"Move a file; safe mode off" },
  { L"rm",         L"rm PATH", L"Delete a file/empty directory; safe mode off" },
  { L"vars",       L"vars [FILTER]", L"Enumerate NVRAM variables" },
  { L"getvar",     L"getvar NAME", L"Hex dump a global or K-UEFI variable" },
  { L"setvar",     L"setvar NAME HEX", L"Write a private K-UEFI variable" },
  { L"delvar",     L"delvar NAME", L"Delete a private K-UEFI variable" },
  { L"settings",   L"settings", L"Show current K-UEFI configuration" },
  { L"set",        L"set KEY VALUE", L"Change theme/mode/mouse/safety/etc." },
  { L"themes",     L"themes", L"List graphical themes" },
  { L"theme",      L"theme N", L"Apply and save a theme" },
  { L"save",       L"save", L"Save settings to NVRAM" },
  { L"load",       L"load", L"Reload settings from NVRAM" },
  { L"resetcfg",   L"resetcfg", L"Restore K-UEFI defaults" },
  { L"log",        L"log", L"Show session log" },
  { L"savelog",    L"savelog", L"Save log to ESP\\EFI\\K-UEFI" },
  { L"screenshot", L"screenshot", L"Save a real 32-bit BMP of GOP" },
  { L"disktest",   L"disktest [N] [BLOCKS]", L"Read-only disk diagnostic" },
  { L"diag",       L"diag", L"Run core nondestructive diagnostics" },
  { L"history",    L"history", L"Show command history" },
  { L"echo",       L"echo TEXT", L"Print text" },
  { L"sleep",      L"sleep MS", L"Stall for milliseconds" },
  { L"clear",      L"clear", L"Clear the console" },
  { L"banner",     L"banner", L"Show the K-UEFI banner" },
  { L"gui",        L"gui", L"Enter native GOP GUI" },
  { L"tui",        L"tui", L"Return to the text menu" },
  { L"reboot",     L"reboot", L"Cold reset through UEFI" },
  { L"warmreset",  L"warmreset", L"Warm reset through UEFI" },
  { L"shutdown",   L"shutdown", L"Shut down through UEFI" },
  { L"exit",       L"exit", L"Leave the console" },
  { L"exitapp",    L"exitapp", L"Exit K-UEFI to OVMF" }
};

STATIC VOID
KUBanner (
  VOID
  )
{
  Print(L"\n  K   K  U   U EEEEE FFFFF III\n");
  Print(L"  K  K   U   U E     F       I\n");
  Print(L"  KKK    U   U EEEE  FFFF    I\n");
  Print(L"  K  K   U   U E     F       I\n");
  Print(L"  K   K   UUU  EEEEE F     III\n\n");
  Print(L"  K-UEFI %s - %s\n", K_UEFI_VERSION, K_UEFI_BUILD);
  Print(L"  Native UEFI firmware workbench for QEMU / OVMF\n\n");
}

VOID
KUCommandHelp (
  IN CONST CHAR16 *Topic
  )
{
  UINTN Index;
  if (Topic == NULL || *Topic == L'\0') {
    Print(L"K-UEFI console: %u documented commands\n", KU_ARRAY_SIZE(mHelp));
    Print(L"HELP ALL shows the complete list. HELP COMMAND shows one syntax line.\n");
    Print(L"Popular: status pci blk vol ls bootlist vars gop settings gui\n");
    return;
  }
  for (Index = 0; Index < KU_ARRAY_SIZE(mHelp); Index++) {
    if (KUStriCmp(Topic, L"all") == 0 || KUStriCmp(Topic, mHelp[Index].Name) == 0) {
      Print(L"  %-13s %-34s %s\n", mHelp[Index].Name, mHelp[Index].Syntax, mHelp[Index].Description);
    }
  }
}

STATIC UINTN
KUTokenize (
  IN OUT CHAR16 *Line,
  OUT CHAR16 **Argv,
  IN UINTN MaxArgv
  )
{
  UINTN Argc;
  CHAR16 *Read;
  CHAR16 *Write;
  CHAR16 Quote;

  Argc = 0;
  Read = Line;
  while (*Read != L'\0' && Argc < MaxArgv) {
    Read = KUSkipSpaces(Read);
    if (*Read == L'\0') break;
    Argv[Argc++] = Read;
    Write = Read;
    Quote = L'\0';
    while (*Read != L'\0') {
      if (Quote == L'\0' && (*Read == L'\"' || *Read == L'\'')) {
        Quote = *Read++;
        continue;
      }
      if (Quote != L'\0' && *Read == Quote) {
        Quote = L'\0';
        Read++;
        continue;
      }
      if (Quote == L'\0' && (*Read == L' ' || *Read == L'\t')) break;
      *Write++ = *Read++;
    }
    if (*Read != L'\0') Read++;
    *Write = L'\0';
  }
  return Argc;
}

STATIC EFI_STATUS
KUParseBootEntry (
  IN CONST CHAR16 *Text,
  OUT UINT16 *Entry
  )
{
  UINT64 Value;
  EFI_STATUS Status;
  Value = 0;
  Status = StrHexToUint64S(Text, NULL, &Value);
  if (EFI_ERROR(Status) || Value > 0xffff) return EFI_INVALID_PARAMETER;
  *Entry = (UINT16)Value;
  return EFI_SUCCESS;
}

STATIC INTN
KUParseOnOff (
  IN CONST CHAR16 *Text
  )
{
  if (KUStriCmp(Text, L"on") == 0 || KUStriCmp(Text, L"yes") == 0 || KUStriCmp(Text, L"1") == 0 || KUStriCmp(Text, L"true") == 0) return 1;
  if (KUStriCmp(Text, L"off") == 0 || KUStriCmp(Text, L"no") == 0 || KUStriCmp(Text, L"0") == 0 || KUStriCmp(Text, L"false") == 0) return 0;
  return -1;
}

STATIC VOID
KUPrintSettings (
  VOID
  )
{
  Print(L"K-UEFI settings (NVRAM variable %s)\n", K_UEFI_VARIABLE);
  Print(L"  default    : %s\n", gKU.Settings.DefaultMode == KuModeGui ? L"gui" : L"tui");
  Print(L"  theme      : %u (%s)\n", gKU.Settings.Theme, gKUThemes[gKU.Settings.Theme].Name);
  Print(L"  mouse      : %u (1..8)\n", gKU.Settings.MouseSpeed);
  Print(L"  scale      : %u (1..3)\n", gKU.Settings.FontScale);
  Print(L"  cursor     : %u (0 arrow, 1 cross, 2 dot, 3 outline)\n", gKU.Settings.CursorStyle);
  Print(L"  safe       : %s\n", KUBoolean(gKU.Settings.SafeMode));
  Print(L"  confirm    : %s\n", KUBoolean(gKU.Settings.ConfirmWrites));
  Print(L"  scanlines  : %s\n", KUBoolean(gKU.Settings.ShowScanlines));
  Print(L"  animations : %s\n", KUBoolean(gKU.Settings.Animations));
  Print(L"  verbose    : %s\n", KUBoolean(gKU.Settings.VerboseLog));
  Print(L"  autosave   : %s\n", KUBoolean(gKU.Settings.AutoSave));
  Print(L"  grid       : %s\n", KUBoolean(gKU.Settings.ShowGrid));
  Print(L"  pointer    : %s\n", gKU.Settings.PointerMode == 1 ? L"absolute" : (gKU.Settings.PointerMode == 2 ? L"relative" : L"auto"));
  Print(L"  contrast   : %s\n", KUBoolean(gKU.Settings.HighContrast));
  Print(L"  compact    : %s\n", KUBoolean(gKU.Settings.CompactSidebar));
  Print(L"Keys: default theme mouse scale cursor safe confirm scanlines animations\n");
  Print(L"      verbose autosave grid pointer contrast compact\n");
}

STATIC EFI_STATUS
KUSetSetting (
  IN CONST CHAR16 *Key,
  IN CONST CHAR16 *Value
  )
{
  EFI_STATUS Status;
  UINT64 Number;
  INTN OnOff;

  Status = EFI_SUCCESS;
  Number = KUParseNumber(Value, &Status);
  OnOff = KUParseOnOff(Value);
  if (KUStriCmp(Key, L"default") == 0 || KUStriCmp(Key, L"mode") == 0) {
    if (KUStriCmp(Value, L"gui") == 0) gKU.Settings.DefaultMode = KuModeGui;
    else if (KUStriCmp(Value, L"tui") == 0) gKU.Settings.DefaultMode = KuModeTui;
    else return EFI_INVALID_PARAMETER;
  } else if (KUStriCmp(Key, L"theme") == 0) {
    if (EFI_ERROR(Status) || Number >= K_UEFI_THEME_COUNT) return EFI_INVALID_PARAMETER;
    gKU.Settings.Theme = (UINT32)Number;
  } else if (KUStriCmp(Key, L"mouse") == 0) {
    if (EFI_ERROR(Status) || Number < 1 || Number > 8) return EFI_INVALID_PARAMETER;
    gKU.Settings.MouseSpeed = (UINT32)Number;
  } else if (KUStriCmp(Key, L"scale") == 0) {
    if (EFI_ERROR(Status) || Number < 1 || Number > 3) return EFI_INVALID_PARAMETER;
    gKU.Settings.FontScale = (UINT32)Number;
  } else if (KUStriCmp(Key, L"cursor") == 0) {
    if (EFI_ERROR(Status) || Number > 3) return EFI_INVALID_PARAMETER;
    gKU.Settings.CursorStyle = (UINT32)Number;
  } else if (KUStriCmp(Key, L"safe") == 0) {
    if (OnOff < 0) return EFI_INVALID_PARAMETER;
    gKU.Settings.SafeMode = OnOff;
  } else if (KUStriCmp(Key, L"confirm") == 0) {
    if (OnOff < 0) return EFI_INVALID_PARAMETER;
    gKU.Settings.ConfirmWrites = OnOff;
  } else if (KUStriCmp(Key, L"scanlines") == 0) {
    if (OnOff < 0) return EFI_INVALID_PARAMETER;
    gKU.Settings.ShowScanlines = OnOff;
  } else if (KUStriCmp(Key, L"animations") == 0) {
    if (OnOff < 0) return EFI_INVALID_PARAMETER;
    gKU.Settings.Animations = OnOff;
  } else if (KUStriCmp(Key, L"verbose") == 0) {
    if (OnOff < 0) return EFI_INVALID_PARAMETER;
    gKU.Settings.VerboseLog = OnOff;
  } else if (KUStriCmp(Key, L"autosave") == 0) {
    if (OnOff < 0) return EFI_INVALID_PARAMETER;
    gKU.Settings.AutoSave = OnOff;
  } else if (KUStriCmp(Key, L"grid") == 0) {
    if (OnOff < 0) return EFI_INVALID_PARAMETER;
    gKU.Settings.ShowGrid = OnOff;
  } else if (KUStriCmp(Key, L"pointer") == 0) {
    if (KUStriCmp(Value, L"auto") == 0) gKU.Settings.PointerMode = 0;
    else if (KUStriCmp(Value, L"absolute") == 0 || KUStriCmp(Value, L"abs") == 0) gKU.Settings.PointerMode = 1;
    else if (KUStriCmp(Value, L"relative") == 0 || KUStriCmp(Value, L"rel") == 0) gKU.Settings.PointerMode = 2;
    else return EFI_INVALID_PARAMETER;
  } else if (KUStriCmp(Key, L"contrast") == 0) {
    if (OnOff < 0) return EFI_INVALID_PARAMETER;
    gKU.Settings.HighContrast = OnOff;
  } else if (KUStriCmp(Key, L"compact") == 0) {
    if (OnOff < 0) return EFI_INVALID_PARAMETER;
    gKU.Settings.CompactSidebar = OnOff;
  } else {
    return EFI_NOT_FOUND;
  }
  if (gKU.Settings.AutoSave) Status = KUSaveSettings();
  KULog(L"Setting %s=%s: %r", Key, Value, Status);
  return Status;
}

EFI_STATUS
KUReadLine (
  IN CONST CHAR16 *Prompt,
  OUT CHAR16 *Buffer,
  IN UINTN BufferSize
  )
{
  UINTN Position;
  EFI_INPUT_KEY Key;
  CHAR16 C;

  if (BufferSize < 2) return EFI_INVALID_PARAMETER;
  Position = 0;
  Buffer[0] = L'\0';
  Print(L"%s", Prompt);
  for (;;) {
    Key = KUGetKey();
    C = Key.UnicodeChar;
    if (C == CHAR_CARRIAGE_RETURN || C == CHAR_LINEFEED) {
      Buffer[Position] = L'\0';
      Print(L"\n");
      return EFI_SUCCESS;
    }
    if (Key.ScanCode == SCAN_ESC || C == 3) {
      Buffer[0] = L'\0';
      Print(L"^C\n");
      return EFI_ABORTED;
    }
    if (C == CHAR_BACKSPACE) {
      if (Position > 0) {
        Position--;
        Buffer[Position] = L'\0';
        Print(L"\b \b");
      }
      continue;
    }
    if (C >= 32 && C != 0x7f && Position + 1 < BufferSize) {
      Buffer[Position++] = C;
      Buffer[Position] = L'\0';
      Print(L"%c", C);
    }
  }
}

STATIC EFI_STATUS
KUConsoleReadLine (
  OUT CHAR16 *Buffer,
  IN UINTN BufferSize
  )
{
  UINTN Position;
  INTN HistoryPosition;
  EFI_INPUT_KEY Key;
  CHAR16 C;

  Position = 0;
  HistoryPosition = -1;
  Buffer[0] = L'\0';
  Print(L"fs%u:%s> ", gKU.FsIndex, gKU.Cwd);
  for (;;) {
    Key = KUGetKey();
    C = Key.UnicodeChar;
    if (Key.ScanCode == SCAN_UP || Key.ScanCode == SCAN_DOWN) {
      if (mHistoryCount > 0) {
        if (Key.ScanCode == SCAN_UP) {
          if (HistoryPosition < 0) HistoryPosition = (INTN)mHistoryCount - 1;
          else if (HistoryPosition > 0) HistoryPosition--;
        } else {
          if (HistoryPosition >= 0 && HistoryPosition + 1 < (INTN)mHistoryCount) HistoryPosition++;
          else HistoryPosition = -1;
        }
        while (Position > 0) { Print(L"\b \b"); Position--; }
        if (HistoryPosition >= 0) {
          StrCpyS(Buffer, BufferSize, mHistory[HistoryPosition]);
          Position = StrLen(Buffer);
          Print(L"%s", Buffer);
        } else Buffer[0] = L'\0';
      }
      continue;
    }
    if (C == CHAR_CARRIAGE_RETURN || C == CHAR_LINEFEED) {
      Buffer[Position] = L'\0';
      Print(L"\n");
      return EFI_SUCCESS;
    }
    if (Key.ScanCode == SCAN_ESC || C == 3) {
      StrCpyS(Buffer, BufferSize, L"exit");
      Print(L"exit\n");
      return EFI_SUCCESS;
    }
    if (C == CHAR_BACKSPACE) {
      if (Position > 0) { Position--; Buffer[Position] = L'\0'; Print(L"\b \b"); }
      continue;
    }
    if (C >= 32 && C != 0x7f && Position + 1 < BufferSize) {
      Buffer[Position++] = C;
      Buffer[Position] = L'\0';
      Print(L"%c", C);
    }
  }
}

STATIC EFI_STATUS
KULaunchFile (
  IN CONST CHAR16 *Path
  )
{
  EFI_STATUS Status;
  EFI_HANDLE FsHandle;
  EFI_HANDLE Image;
  EFI_DEVICE_PATH_PROTOCOL *DevicePath;
  CHAR16 Resolved[K_UEFI_MAX_PATH];
  UINTN ExitSize;
  CHAR16 *ExitData;

  Status = KUResolvePath(Path, Resolved, sizeof(Resolved));
  if (EFI_ERROR(Status)) return Status;
  Status = KUGetFsHandle(gKU.FsIndex, &FsHandle);
  if (EFI_ERROR(Status)) return Status;
  DevicePath = FileDevicePath(FsHandle, Resolved);
  if (DevicePath == NULL) return EFI_OUT_OF_RESOURCES;
  Image = NULL;
  ExitData = NULL;
  ExitSize = 0;
  Status = gBS->LoadImage(FALSE, gKU.ImageHandle, DevicePath, NULL, 0, &Image);
  if (!EFI_ERROR(Status)) Status = gBS->StartImage(Image, &ExitSize, &ExitData);
  if (ExitData != NULL) { Print(L"Exit data: %s\n", ExitData); FreePool(ExitData); }
  FreePool(DevicePath);
  KULog(L"Run %s: %r", Resolved, Status);
  return Status;
}

STATIC EFI_STATUS
KUPower (
  IN EFI_RESET_TYPE Type
  )
{
  EFI_STATUS Status;
  Status = KUConfirm(Type == EfiResetShutdown ? L"Shut down this QEMU virtual machine?" : L"Reset this QEMU virtual machine?");
  if (EFI_ERROR(Status)) return Status;
  KUSaveSettings();
  gRT->ResetSystem(Type, EFI_SUCCESS, 0, NULL);
  return EFI_DEVICE_ERROR;
}

EFI_STATUS
KUExecuteCommand (
  IN OUT CHAR16 *Line
  )
{
  CHAR16 *Argv[24];
  UINTN Argc;
  EFI_STATUS Status;
  UINT64 Number;
  UINT64 Number2;
  UINT16 Entry;
  UINTN Index;

  KUTrim(Line);
  if (*Line == L'\0' || *Line == L'#') return EFI_SUCCESS;
  Argc = KUTokenize(Line, Argv, KU_ARRAY_SIZE(Argv));
  if (Argc == 0) return EFI_SUCCESS;
  Status = EFI_SUCCESS;

  if (KUStriCmp(Argv[0], L"help") == 0 || KUStriCmp(Argv[0], L"?") == 0 || KUStriCmp(Argv[0], L"commands") == 0) {
    KUCommandHelp(Argc > 1 ? Argv[1] : NULL);
  } else if (KUStriCmp(Argv[0], L"clear") == 0 || KUStriCmp(Argv[0], L"cls") == 0) {
    gST->ConOut->ClearScreen(gST->ConOut);
  } else if (KUStriCmp(Argv[0], L"ver") == 0 || KUStriCmp(Argv[0], L"version") == 0 || KUStriCmp(Argv[0], L"about") == 0) {
    Print(L"K-UEFI %s (%s), native X64 UEFI application\n", K_UEFI_VERSION, K_UEFI_BUILD);
  } else if (KUStriCmp(Argv[0], L"banner") == 0) {
    KUBanner();
  } else if (KUStriCmp(Argv[0], L"echo") == 0) {
    for (Index = 1; Index < Argc; Index++) Print(L"%s%s", Argv[Index], Index + 1 < Argc ? L" " : L"\n");
    if (Argc == 1) Print(L"\n");
  } else if (KUStriCmp(Argv[0], L"status") == 0 || KUStriCmp(Argv[0], L"sysinfo") == 0) {
    KUSystemSummary();
  } else if (KUStriCmp(Argv[0], L"firmware") == 0 || KUStriCmp(Argv[0], L"fw") == 0) {
    KUFirmwareInfo();
  } else if (KUStriCmp(Argv[0], L"cpu") == 0) {
    KUCpuInfo();
  } else if (KUStriCmp(Argv[0], L"mem") == 0 || KUStriCmp(Argv[0], L"memory") == 0) {
    KUMemoryInfo();
  } else if (KUStriCmp(Argv[0], L"memmap") == 0) {
    KUMemoryMap();
  } else if (KUStriCmp(Argv[0], L"memtest") == 0 || KUStriCmp(Argv[0], L"membench") == 0) {
    Status = KUMemoryBenchmark();
  } else if (KUStriCmp(Argv[0], L"pci") == 0 || KUStriCmp(Argv[0], L"lspci") == 0) {
    KUPciList();
  } else if (KUStriCmp(Argv[0], L"devices") == 0 || KUStriCmp(Argv[0], L"dev") == 0) {
    KUDeviceSummary();
  } else if (KUStriCmp(Argv[0], L"blk") == 0 || KUStriCmp(Argv[0], L"disk") == 0 || KUStriCmp(Argv[0], L"disks") == 0) {
    KUBlockList();
  } else if (KUStriCmp(Argv[0], L"net") == 0 || KUStriCmp(Argv[0], L"network") == 0) {
    KUNetworkList();
  } else if (KUStriCmp(Argv[0], L"usb") == 0) {
    KUUsbList();
  } else if (KUStriCmp(Argv[0], L"gop") == 0 || KUStriCmp(Argv[0], L"video") == 0) {
    KUGopInfo();
  } else if (KUStriCmp(Argv[0], L"gopmode") == 0 || KUStriCmp(Argv[0], L"videomode") == 0) {
    if (Argc < 2) return EFI_INVALID_PARAMETER;
    Number = KUParseNumber(Argv[1], &Status);
    if (!EFI_ERROR(Status)) Status = KUSetGopMode((UINTN)Number);
  } else if (KUStriCmp(Argv[0], L"input") == 0 || KUStriCmp(Argv[0], L"mouse") == 0) {
    KUInputInfo();
  } else if (KUStriCmp(Argv[0], L"tables") == 0 || KUStriCmp(Argv[0], L"acpi") == 0 || KUStriCmp(Argv[0], L"smbios") == 0) {
    KUConfigurationTables();
  } else if (KUStriCmp(Argv[0], L"secure") == 0 || KUStriCmp(Argv[0], L"security") == 0 || KUStriCmp(Argv[0], L"secureboot") == 0) {
    KUSecurityInfo();
  } else if (KUStriCmp(Argv[0], L"tpm") == 0 || KUStriCmp(Argv[0], L"tcg2") == 0) {
    KUTpmInfo();
  } else if (KUStriCmp(Argv[0], L"time") == 0 || KUStriCmp(Argv[0], L"date") == 0) {
    KUPrintTime();
  } else if (KUStriCmp(Argv[0], L"settime") == 0) {
    EFI_TIME Time;
    if (Argc < 7) return EFI_INVALID_PARAMETER;
    ZeroMem(&Time, sizeof(Time));
    Time.Year = (UINT16)KUParseNumber(Argv[1], &Status);
    Time.Month = (UINT8)KUParseNumber(Argv[2], &Status);
    Time.Day = (UINT8)KUParseNumber(Argv[3], &Status);
    Time.Hour = (UINT8)KUParseNumber(Argv[4], &Status);
    Time.Minute = (UINT8)KUParseNumber(Argv[5], &Status);
    Time.Second = (UINT8)KUParseNumber(Argv[6], &Status);
    Status = KUSetRtc(&Time);
  } else if (KUStriCmp(Argv[0], L"bootlist") == 0 || KUStriCmp(Argv[0], L"boot") == 0) {
    KUBootList();
  } else if (KUStriCmp(Argv[0], L"bootnext") == 0) {
    if (Argc < 2) return EFI_INVALID_PARAMETER;
    Status = KUParseBootEntry(Argv[1], &Entry);
    if (!EFI_ERROR(Status)) Status = KUBootSetNext(Entry);
  } else if (KUStriCmp(Argv[0], L"bootclear") == 0) {
    Status = KUBootClearNext();
  } else if (KUStriCmp(Argv[0], L"bootdel") == 0 || KUStriCmp(Argv[0], L"bootdelete") == 0) {
    if (Argc < 2) return EFI_INVALID_PARAMETER;
    Status = KUParseBootEntry(Argv[1], &Entry);
    if (!EFI_ERROR(Status)) Status = KUBootDelete(Entry);
  } else if (KUStriCmp(Argv[0], L"bootup") == 0 || KUStriCmp(Argv[0], L"bootdown") == 0) {
    if (Argc < 2) return EFI_INVALID_PARAMETER;
    Status = KUParseBootEntry(Argv[1], &Entry);
    if (!EFI_ERROR(Status)) Status = KUBootMove(Entry, KUStriCmp(Argv[0], L"bootup") == 0);
  } else if (KUStriCmp(Argv[0], L"bootlaunch") == 0) {
    if (Argc < 2) return EFI_INVALID_PARAMETER;
    Status = KUParseBootEntry(Argv[1], &Entry);
    if (!EFI_ERROR(Status)) Status = KUBootLaunch(Entry);
  } else if (KUStriCmp(Argv[0], L"bootadd") == 0) {
    if (Argc < 3) return EFI_INVALID_PARAMETER;
    Status = KUBootAdd(Argv[1], gKU.FsIndex, Argv[2]);
  } else if (KUStriCmp(Argv[0], L"boottimeout") == 0) {
    if (Argc < 2) return EFI_INVALID_PARAMETER;
    Number = KUParseNumber(Argv[1], &Status);
    if (!EFI_ERROR(Status) && Number <= 0xffff) Status = KUBootSetTimeout((UINT16)Number);
  } else if (KUStriCmp(Argv[0], L"aurora") == 0 || KUStriCmp(Argv[0], L"auroraos") == 0) {
    Status = KULaunchFile(L"\\EFI\\AuroraOS\\AuroraOS.efi");
  } else if (KUStriCmp(Argv[0], L"run") == 0 || KUStriCmp(Argv[0], L"chain") == 0) {
    if (Argc < 2) return EFI_INVALID_PARAMETER;
    Status = KULaunchFile(Argv[1]);
  } else if (KUStriCmp(Argv[0], L"vol") == 0 || KUStriCmp(Argv[0], L"volumes") == 0 || KUStriCmp(Argv[0], L"fs") == 0) {
    KUVolumeList();
  } else if (KUStriCmp(Argv[0], L"use") == 0 || KUStriCmp(Argv[0], L"mount") == 0) {
    EFI_HANDLE Handle;
    if (Argc < 2) return EFI_INVALID_PARAMETER;
    Number = KUParseNumber(Argv[1], &Status);
    if (!EFI_ERROR(Status)) Status = KUGetFsHandle((UINTN)Number, &Handle);
    if (!EFI_ERROR(Status)) { gKU.FsIndex = (UINTN)Number; StrCpyS(gKU.Cwd, K_UEFI_MAX_PATH, L"\\"); }
  } else if (KUStriCmp(Argv[0], L"pwd") == 0) {
    Print(L"fs%u:%s\n", gKU.FsIndex, gKU.Cwd);
  } else if (KUStriCmp(Argv[0], L"cd") == 0) {
    CHAR16 Resolved[K_UEFI_MAX_PATH];
    if (Argc < 2) StrCpyS(gKU.Cwd, K_UEFI_MAX_PATH, L"\\");
    else {
      Status = KUResolvePath(Argv[1], Resolved, sizeof(Resolved));
      if (!EFI_ERROR(Status)) StrCpyS(gKU.Cwd, K_UEFI_MAX_PATH, Resolved);
    }
  } else if (KUStriCmp(Argv[0], L"ls") == 0 || KUStriCmp(Argv[0], L"dir") == 0) {
    Status = KUListDirectory(Argc > 1 ? Argv[1] : gKU.Cwd);
  } else if (KUStriCmp(Argv[0], L"cat") == 0 || KUStriCmp(Argv[0], L"type") == 0 || KUStriCmp(Argv[0], L"read") == 0) {
    if (Argc < 2) return EFI_INVALID_PARAMETER;
    Status = KUReadTextFile(Argv[1], FALSE);
  } else if (KUStriCmp(Argv[0], L"hex") == 0 || KUStriCmp(Argv[0], L"dump") == 0) {
    if (Argc < 2) return EFI_INVALID_PARAMETER;
    Status = KUReadTextFile(Argv[1], TRUE);
  } else if (KUStriCmp(Argv[0], L"write") == 0 || KUStriCmp(Argv[0], L"append") == 0) {
    BOOLEAN Append;
    Append = KUStriCmp(Argv[0], L"append") == 0;
    if (Argc < 2) return EFI_INVALID_PARAMETER;
    Status = KUConfirm(L"Write to the real virtual filesystem?");
    if (!EFI_ERROR(Status)) {
      if (Argc == 2) Status = KUWriteTextFile(Argv[1], L"", Append);
      else {
        CHAR16 Text[K_UEFI_COMMAND_WIDTH];
        StrCpyS(Text, KU_ARRAY_SIZE(Text), Argv[2]);
        for (Index = 3; Index < Argc; Index++) { StrnCatS(Text, KU_ARRAY_SIZE(Text), L" ", 2); StrnCatS(Text, KU_ARRAY_SIZE(Text), Argv[Index], K_UEFI_COMMAND_WIDTH - StrLen(Text) - 1); }
        Status = KUWriteTextFile(Argv[1], Text, Append);
      }
    }
  } else if (KUStriCmp(Argv[0], L"touch") == 0) {
    if (Argc < 2) return EFI_INVALID_PARAMETER;
    Status = KUWriteTextFile(Argv[1], L"", TRUE);
  } else if (KUStriCmp(Argv[0], L"mkdir") == 0 || KUStriCmp(Argv[0], L"md") == 0) {
    if (Argc < 2) return EFI_INVALID_PARAMETER;
    Status = KUMakeDirectory(Argv[1]);
  } else if (KUStriCmp(Argv[0], L"cp") == 0 || KUStriCmp(Argv[0], L"copy") == 0) {
    if (Argc < 3) return EFI_INVALID_PARAMETER;
    Status = KUCopyFile(Argv[1], Argv[2]);
  } else if (KUStriCmp(Argv[0], L"mv") == 0 || KUStriCmp(Argv[0], L"move") == 0) {
    if (Argc < 3) return EFI_INVALID_PARAMETER;
    Status = KUMoveFile(Argv[1], Argv[2]);
  } else if (KUStriCmp(Argv[0], L"rm") == 0 || KUStriCmp(Argv[0], L"del") == 0) {
    if (Argc < 2) return EFI_INVALID_PARAMETER;
    Status = KUDeletePath(Argv[1]);
  } else if (KUStriCmp(Argv[0], L"vars") == 0 || KUStriCmp(Argv[0], L"nvram") == 0) {
    KUVariableList(Argc > 1 ? Argv[1] : NULL);
  } else if (KUStriCmp(Argv[0], L"getvar") == 0 || KUStriCmp(Argv[0], L"showvar") == 0) {
    if (Argc < 2) return EFI_INVALID_PARAMETER;
    Status = KUShowVariable(Argv[1]);
  } else if (KUStriCmp(Argv[0], L"setvar") == 0) {
    if (Argc < 3) return EFI_INVALID_PARAMETER;
    Status = KUSetPrivateVariable(Argv[1], Argv[2]);
  } else if (KUStriCmp(Argv[0], L"delvar") == 0) {
    if (Argc < 2) return EFI_INVALID_PARAMETER;
    Status = KUDeletePrivateVariable(Argv[1]);
  } else if (KUStriCmp(Argv[0], L"settings") == 0 || KUStriCmp(Argv[0], L"config") == 0) {
    KUPrintSettings();
  } else if (KUStriCmp(Argv[0], L"set") == 0) {
    if (Argc < 3) { KUPrintSettings(); return EFI_INVALID_PARAMETER; }
    Status = KUSetSetting(Argv[1], Argv[2]);
  } else if (KUStriCmp(Argv[0], L"themes") == 0) {
    for (Index = 0; Index < K_UEFI_THEME_COUNT; Index++) Print(L" %u: %s%s\n", Index, gKUThemes[Index].Name, Index == gKU.Settings.Theme ? L" [active]" : L"");
  } else if (KUStriCmp(Argv[0], L"theme") == 0) {
    if (Argc < 2) { KUSetSetting(L"theme", L"0"); }
    else {
      for (Index = 0; Index < K_UEFI_THEME_COUNT; Index++) {
        if (KUStriCmp(Argv[1], gKUThemes[Index].Name) == 0) break;
      }
      if (Index < K_UEFI_THEME_COUNT) gKU.Settings.Theme = (UINT32)Index;
      else Status = KUSetSetting(L"theme", Argv[1]);
      if (gKU.Settings.AutoSave) Status = KUSaveSettings();
    }
  } else if (KUStriCmp(Argv[0], L"save") == 0) {
    Status = KUSaveSettings();
  } else if (KUStriCmp(Argv[0], L"load") == 0) {
    Status = KULoadSettings();
  } else if (KUStriCmp(Argv[0], L"resetcfg") == 0 || KUStriCmp(Argv[0], L"defaults") == 0) {
    Status = KUConfirm(L"Reset all K-UEFI settings and write defaults to NVRAM?");
    if (!EFI_ERROR(Status)) { KULoadDefaults(); Status = KUSaveSettings(); }
  } else if (KUStriCmp(Argv[0], L"log") == 0) {
    KUShowLog();
  } else if (KUStriCmp(Argv[0], L"savelog") == 0) {
    Status = KUSaveLog();
  } else if (KUStriCmp(Argv[0], L"screenshot") == 0 || KUStriCmp(Argv[0], L"shot") == 0) {
    Status = KUScreenshot();
  } else if (KUStriCmp(Argv[0], L"disktest") == 0 || KUStriCmp(Argv[0], L"diskread") == 0) {
    Number = 0; Number2 = 32;
    if (Argc > 1) Number = KUParseNumber(Argv[1], &Status);
    if (Argc > 2) Number2 = KUParseNumber(Argv[2], &Status);
    Status = KUDiagnosticReadTest((UINTN)Number, (UINTN)Number2);
  } else if (KUStriCmp(Argv[0], L"diag") == 0 || KUStriCmp(Argv[0], L"selftest") == 0) {
    Print(L"[1/3] Memory allocation and copy benchmark\n"); Status = KUMemoryBenchmark();
    Print(L"[2/3] Block I/O enumeration\n"); KUBlockList();
    Print(L"[3/3] GOP and input\n"); KUGopInfo(); KUUsbList();
  } else if (KUStriCmp(Argv[0], L"history") == 0) {
    for (Index = 0; Index < mHistoryCount; Index++) Print(L"%3u %s\n", Index + 1, mHistory[Index]);
  } else if (KUStriCmp(Argv[0], L"sleep") == 0 || KUStriCmp(Argv[0], L"delay") == 0) {
    if (Argc < 2) return EFI_INVALID_PARAMETER;
    Number = KUParseNumber(Argv[1], &Status);
    if (!EFI_ERROR(Status) && Number <= 60000) gBS->Stall((UINTN)Number * 1000);
  } else if (KUStriCmp(Argv[0], L"gui") == 0) {
    Status = KUGui();
    if (Status == EFI_SUCCESS) { gKU.Running = FALSE; mConsoleExit = TRUE; }
    if (Status == EFI_ABORTED) Status = EFI_SUCCESS;
  } else if (KUStriCmp(Argv[0], L"tui") == 0 || KUStriCmp(Argv[0], L"menu") == 0) {
    mConsoleExit = TRUE;
  } else if (KUStriCmp(Argv[0], L"reboot") == 0 || KUStriCmp(Argv[0], L"reset") == 0) {
    Status = KUPower(EfiResetCold);
  } else if (KUStriCmp(Argv[0], L"warmreset") == 0) {
    Status = KUPower(EfiResetWarm);
  } else if (KUStriCmp(Argv[0], L"shutdown") == 0 || KUStriCmp(Argv[0], L"poweroff") == 0) {
    Status = KUPower(EfiResetShutdown);
  } else if (KUStriCmp(Argv[0], L"exit") == 0 || KUStriCmp(Argv[0], L"quit") == 0) {
    mConsoleExit = TRUE;
  } else if (KUStriCmp(Argv[0], L"exitapp") == 0) {
    gKU.Running = FALSE;
    mConsoleExit = TRUE;
  } else {
    Print(L"Unknown command: %s. Type HELP ALL.\n", Argv[0]);
    return EFI_SUCCESS;
  }
  return Status;
}

VOID
KUConsole (
  VOID
  )
{
  CHAR16 Line[K_UEFI_COMMAND_WIDTH];
  EFI_STATUS Status;
  UINTN Index;

  mConsoleExit = FALSE;
  gST->ConOut->SetAttribute(gST->ConOut, EFI_TEXT_ATTR(EFI_LIGHTGRAY, EFI_BLACK));
  gST->ConOut->ClearScreen(gST->ConOut);
  KUBanner();
  Print(L"Type HELP ALL for all commands. Esc or EXIT returns to TUI.\n");
  Print(L"Safe mode is %s. SET SAFE OFF enables destructive operations.\n\n", KUBoolean(gKU.Settings.SafeMode));
  KUFlushKeys();
  while (!mConsoleExit && gKU.Running) {
    Status = KUConsoleReadLine(Line, KU_ARRAY_SIZE(Line));
    if (EFI_ERROR(Status)) break;
    KUTrim(Line);
    if (*Line == L'\0') continue;
    if (mHistoryCount == K_UEFI_HISTORY) {
      CopyMem(&mHistory[0], &mHistory[1], (K_UEFI_HISTORY - 1) * sizeof(mHistory[0]));
      mHistoryCount--;
    }
    StrCpyS(mHistory[mHistoryCount++], K_UEFI_COMMAND_WIDTH, Line);
    Status = KUExecuteCommand(Line);
    if (EFI_ERROR(Status)) {
      Print(L"[%r] 0x%lx", Status, (UINT64)Status);
      if (Status == EFI_SECURITY_VIOLATION) Print(L" - safe mode blocked this operation");
      if (Status == EFI_INVALID_PARAMETER) Print(L" - check HELP and command arguments");
      Print(L"\n");
    }
    if (gKU.Settings.VerboseLog) {
      Index = gKULogCount;
      if (Index > 0) Print(L"Log: %s\n", gKULog[Index - 1]);
    }
  }
}

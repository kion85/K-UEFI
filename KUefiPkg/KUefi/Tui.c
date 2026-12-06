#include <KUefi.h>

#define KU_MENU_BACK      ((UINTN)-1)
#define KU_MENU_CONSOLE   ((UINTN)-2)
#define KU_MENU_GRAPHICS  ((UINTN)-3)

STATIC UINTN
KUTuiAccent (
  VOID
  )
{
  STATIC CONST UINT8 Colors[K_UEFI_THEME_COUNT] = {
    EFI_LIGHTCYAN, EFI_LIGHTGREEN, EFI_YELLOW, EFI_LIGHTMAGENTA, EFI_LIGHTBLUE, EFI_WHITE
  };
  return Colors[gKU.Settings.Theme];
}

UINTN
KURunMenu (
  IN CONST CHAR16 *Title,
  IN CONST CHAR16 *Subtitle,
  IN CONST KU_MENU_ITEM *Items,
  IN UINTN Count
  )
{
  UINTN Selected;
  UINTN Top;
  UINTN Visible;
  UINTN Columns;
  UINTN Rows;
  UINTN Index;
  EFI_INPUT_KEY Key;

  Selected = 0;
  Top = 0;
  KUFlushKeys();
  for (;;) {
    Columns = 80;
    Rows = 25;
    gST->ConOut->QueryMode(gST->ConOut, gST->ConOut->Mode->Mode, &Columns, &Rows);
    Visible = Rows > 10 ? Rows - 10 : 10;
    if (Visible > Count) Visible = Count;
    if (Selected < Top) Top = Selected;
    if (Selected >= Top + Visible) Top = Selected - Visible + 1;
    if (Top + Visible > Count) Top = Count > Visible ? Count - Visible : 0;

    gST->ConOut->ClearScreen(gST->ConOut);
    gST->ConOut->SetAttribute(gST->ConOut, EFI_TEXT_ATTR(EFI_BLACK, KUTuiAccent()));
    Print(L" K-UEFI %s  |  %s", K_UEFI_VERSION, Title);
    gST->ConOut->SetAttribute(gST->ConOut, EFI_TEXT_ATTR(KUTuiAccent(), EFI_BLACK));
    Print(L"\n +------------------------------------------------------------------------------+\n");
    gST->ConOut->SetAttribute(gST->ConOut, EFI_TEXT_ATTR(EFI_LIGHTGRAY, EFI_BLACK));
    Print(L" | %-76s |\n", Subtitle);
    gST->ConOut->SetAttribute(gST->ConOut, EFI_TEXT_ATTR(KUTuiAccent(), EFI_BLACK));
    Print(L" +------------------------------------------------------------------------------+\n");
    for (Index = Top; Index < Top + Visible; Index++) {
      if (Index == Selected) {
        gST->ConOut->SetAttribute(gST->ConOut, EFI_TEXT_ATTR(EFI_BLACK, EFI_LIGHTGRAY));
        Print(L" > %2u. %-40.40s ", Index + 1, Items[Index].Title);
        Print(L"%-31.31s \n", Items[Index].Hint);
      } else {
        gST->ConOut->SetAttribute(gST->ConOut, EFI_TEXT_ATTR(EFI_LIGHTGRAY, EFI_BLACK));
        Print(L"   %2u. %-40.40s ", Index + 1, Items[Index].Title);
        gST->ConOut->SetAttribute(gST->ConOut, EFI_TEXT_ATTR(EFI_DARKGRAY, EFI_BLACK));
        Print(L"%-31.31s \n", Items[Index].Hint);
      }
    }
    gST->ConOut->SetAttribute(gST->ConOut, EFI_TEXT_ATTR(KUTuiAccent(), EFI_BLACK));
    Print(L"\n [%u/%u]  Theme: %s  Safe: %s\n", Selected + 1, Count, gKUThemes[gKU.Settings.Theme].Name, KUBoolean(gKU.Settings.SafeMode));
    gST->ConOut->SetAttribute(gST->ConOut, EFI_TEXT_ATTR(EFI_LIGHTGRAY, EFI_BLACK));
    Print(L" Arrows/PgUp/PgDn navigate | Enter select | Esc back | F2 GUI | F8 console\n");

    Key = KUGetKey();
    switch (Key.ScanCode) {
      case SCAN_UP:
        Selected = Selected == 0 ? Count - 1 : Selected - 1;
        break;
      case SCAN_DOWN:
        Selected = Selected + 1 >= Count ? 0 : Selected + 1;
        break;
      case SCAN_PAGE_UP:
        Selected = Selected > Visible ? Selected - Visible : 0;
        break;
      case SCAN_PAGE_DOWN:
        Selected = Selected + Visible < Count ? Selected + Visible : Count - 1;
        break;
      case SCAN_HOME:
        Selected = 0;
        break;
      case SCAN_END:
        Selected = Count - 1;
        break;
      case SCAN_ESC:
        return KU_MENU_BACK;
      case SCAN_F2:
        return KU_MENU_GRAPHICS;
      case SCAN_F8:
        return KU_MENU_CONSOLE;
      default:
        if (Key.UnicodeChar == CHAR_CARRIAGE_RETURN || Key.UnicodeChar == CHAR_LINEFEED) return Items[Selected].Id;
        if (Key.UnicodeChar >= L'1' && Key.UnicodeChar <= L'9' && (UINTN)(Key.UnicodeChar - L'1') < Count) {
          Selected = (UINTN)(Key.UnicodeChar - L'1');
          return Items[Selected].Id;
        }
        break;
    }
  }
}

STATIC EFI_STATUS
KUTuiCommand (
  IN CONST CHAR16 *Title,
  IN CONST CHAR16 *Command
  )
{
  CHAR16 Line[K_UEFI_COMMAND_WIDTH];
  EFI_STATUS Status;

  KUHeader(Title, Command);
  StrCpyS(Line, KU_ARRAY_SIZE(Line), Command);
  Status = KUExecuteCommand(Line);
  if (EFI_ERROR(Status)) {
    Print(L"\nOperation failed: %r (0x%lx)", Status, (UINT64)Status);
    if (Status == EFI_SECURITY_VIOLATION) Print(L"\nSafe mode blocked it. Use Appearance & Settings to disable safe mode.");
    Print(L"\n");
  } else {
    Print(L"\nOperation completed: %r\n", Status);
  }
  KULog(L"TUI command %s: %r", Command, Status);
  KUPause();
  return Status;
}

STATIC EFI_STATUS
KUTuiPromptCommand (
  IN CONST CHAR16 *Title,
  IN CONST CHAR16 *Format,
  IN CONST CHAR16 *Prompt
  )
{
  CHAR16 Arguments[K_UEFI_COMMAND_WIDTH];
  CHAR16 Command[K_UEFI_COMMAND_WIDTH];
  EFI_STATUS Status;

  KUHeader(Title, L"Enter arguments; quotes are supported. Esc cancels.");
  Status = KUReadLine(Prompt, Arguments, KU_ARRAY_SIZE(Arguments));
  if (EFI_ERROR(Status)) return Status;
  UnicodeSPrint(Command, sizeof(Command), Format, Arguments);
  return KUTuiCommand(Title, Command);
}

STATIC VOID
KUTuiCommandMenu (
  IN CONST CHAR16 *Title,
  IN CONST CHAR16 *Subtitle,
  IN CONST KU_MENU_ITEM *Items,
  IN UINTN Count
  )
{
  UINTN Choice;
  CONST CHAR16 *Command;
  CONST CHAR16 *Separator;
  CHAR16 Format[K_UEFI_COMMAND_WIDTH];
  EFI_STATUS GuiStatus;

  while (gKU.Running) {
    Choice = KURunMenu(Title, Subtitle, Items, Count);
    if (Choice == KU_MENU_BACK) return;
    if (Choice == KU_MENU_CONSOLE) { KUConsole(); continue; }
    if (Choice == KU_MENU_GRAPHICS) {
      GuiStatus = KUGui();
      if (GuiStatus == EFI_SUCCESS) { gKU.Running = FALSE; return; }
      continue;
    }
    if (Choice >= Count) continue;
    Command = Items[Choice].Hint;
    if (Command[0] != L'?') {
      KUTuiCommand(Items[Choice].Title, Command);
      continue;
    }
    Separator = Command + 1;
    while (*Separator != L'\0' && *Separator != L'|') Separator++;
    if (*Separator != L'|') continue;
    StrnCpyS(Format, KU_ARRAY_SIZE(Format), Command + 1, (Separator - Command - 1));
    KUTuiPromptCommand(Items[Choice].Title, Format, Separator + 1);
  }
}

STATIC VOID
KUTuiSystem (
  VOID
  )
{
  STATIC CONST KU_MENU_ITEM Items[] = {
    { L"System dashboard", L"status", 0 },
    { L"Firmware and UEFI revision", L"firmware", 1 },
    { L"Processor and CPUID features", L"cpu", 2 },
    { L"Memory summary", L"mem", 3 },
    { L"Complete memory map", L"memmap", 4 },
    { L"ACPI / SMBIOS / config tables", L"tables", 5 },
    { L"Real-time clock", L"time", 6 },
    { L"Set virtual RTC", L"?settime %s|YYYY MM DD HH MM SS: ", 7 },
    { L"Secure Boot status", L"secure", 8 },
    { L"TPM / TCG2 capability", L"tpm", 9 },
    { L"Run an EFI application", L"?run %s|Path: ", 10 }
  };
  KUTuiCommandMenu(L"SYSTEM INFORMATION", L"Live UEFI, CPU, memory, firmware and table data", Items, KU_ARRAY_SIZE(Items));
}

STATIC VOID
KUTuiDevices (
  VOID
  )
{
  STATIC CONST KU_MENU_ITEM Items[] = {
    { L"Device protocol overview", L"devices", 0 },
    { L"PCI buses and functions", L"pci", 1 },
    { L"Block devices and media", L"blk", 2 },
    { L"Network adapters and MAC", L"net", 3 },
    { L"USB and pointer summary", L"usb", 4 },
    { L"GOP framebuffer and modes", L"gop", 5 },
    { L"Change graphics mode", L"?gopmode %s|GOP mode number: ", 6 },
    { L"Keyboard and mouse details", L"input", 7 },
    { L"Read-only disk diagnostic", L"?disktest %s|[disk index] [block count]: ", 8 },
    { L"Save GOP screenshot", L"screenshot", 9 }
  };
  KUTuiCommandMenu(L"DEVICES & BUSES", L"Real protocol handles, PCI config space, media and graphics", Items, KU_ARRAY_SIZE(Items));
}

STATIC VOID
KUTuiBoot (
  VOID
  )
{
  STATIC CONST KU_MENU_ITEM Items[] = {
    { L"Launch AuroraOS", L"aurora", 0 },
    { L"Register AuroraOS in OVMF", L"bootadd \"AuroraOS\" \\EFI\\AuroraOS\\AuroraOS.efi", 1 },
    { L"View BootOrder and Boot####", L"bootlist", 2 },
    { L"Set one-shot BootNext", L"?bootnext %s|Boot entry in hex (for example 0001): ", 3 },
    { L"Clear BootNext", L"bootclear", 4 },
    { L"Launch a boot option", L"?bootlaunch %s|Boot entry in hex: ", 5 },
    { L"Move option up", L"?bootup %s|Boot entry in hex: ", 6 },
    { L"Move option down", L"?bootdown %s|Boot entry in hex: ", 7 },
    { L"Create a boot option", L"?bootadd %s|\"Display name\" \\path\\file.efi: ", 8 },
    { L"Delete a boot option", L"?bootdel %s|Boot entry in hex: ", 9 },
    { L"Set firmware boot timeout", L"?boottimeout %s|Seconds: ", 10 },
    { L"Launch EFI file directly", L"?run %s|ESP file path: ", 11 }
  };
  KUTuiCommandMenu(L"BOOT MANAGER", L"Persistent changes require safe mode off; every write asks confirmation", Items, KU_ARRAY_SIZE(Items));
}

STATIC VOID
KUTuiStorage (
  VOID
  )
{
  STATIC CONST KU_MENU_ITEM Items[] = {
    { L"Volumes and free space", L"vol", 0 },
    { L"Select active filesystem", L"?use %s|Filesystem index: ", 1 },
    { L"Current directory", L"pwd", 2 },
    { L"List directory", L"?ls %s|Path (empty means root): ", 3 },
    { L"Change directory", L"?cd %s|Directory: ", 4 },
    { L"Read text file", L"?cat %s|File path: ", 5 },
    { L"Hex dump file", L"?hex %s|File path: ", 6 },
    { L"Create directory tree", L"?mkdir %s|Directory path: ", 7 },
    { L"Write text file", L"?write %s|PATH TEXT: ", 8 },
    { L"Append text file", L"?append %s|PATH TEXT: ", 9 },
    { L"Copy file", L"?cp %s|SOURCE DESTINATION: ", 10 },
    { L"Move file", L"?mv %s|SOURCE DESTINATION: ", 11 },
    { L"Delete file / empty directory", L"?rm %s|Path: ", 12 },
    { L"Launch EFI file", L"?run %s|File path: ", 13 },
    { L"Save session log to ESP", L"savelog", 14 }
  };
  KUTuiCommandMenu(L"STORAGE & FILES", L"Paths accept fs0:\\file, absolute paths and paths relative to the current directory", Items, KU_ARRAY_SIZE(Items));
}

STATIC VOID
KUTuiSecurity (
  VOID
  )
{
  STATIC CONST KU_MENU_ITEM Items[] = {
    { L"Secure Boot and key presence", L"secure", 0 },
    { L"TPM / TCG2 information", L"tpm", 1 },
    { L"Enumerate all NVRAM variables", L"vars", 2 },
    { L"Filter NVRAM variables", L"?vars %s|Case-insensitive name filter: ", 3 },
    { L"Hex dump a variable", L"?getvar %s|Variable name: ", 4 },
    { L"Set private K-UEFI variable", L"?setvar %s|NAME HEXDATA: ", 5 },
    { L"Delete private K-UEFI variable", L"?delvar %s|Variable name: ", 6 },
    { L"Show K-UEFI safety settings", L"settings", 7 },
    { L"Disable safe mode", L"set safe off", 8 },
    { L"Enable safe mode", L"set safe on", 9 },
    { L"Save current configuration", L"save", 10 }
  };
  KUTuiCommandMenu(L"SECURITY & NVRAM", L"K-UEFI never automatically clears Secure Boot keys or global variables", Items, KU_ARRAY_SIZE(Items));
}

STATIC VOID
KUTuiDiagnostics (
  VOID
  )
{
  STATIC CONST KU_MENU_ITEM Items[] = {
    { L"Full nondestructive diagnostic", L"diag", 0 },
    { L"16 MiB memory benchmark", L"memtest", 1 },
    { L"Read-only disk test", L"?disktest %s|[disk index] [block count]: ", 2 },
    { L"PCI enumeration test", L"pci", 3 },
    { L"Block I/O inventory", L"blk", 4 },
    { L"GOP capability inventory", L"gop", 5 },
    { L"Pointer and keyboard test info", L"input", 6 },
    { L"Memory map consistency view", L"memmap", 7 },
    { L"Save diagnostic log", L"savelog", 8 },
    { L"Capture screen evidence", L"screenshot", 9 }
  };
  KUTuiCommandMenu(L"DIAGNOSTICS", L"Tests are read-only except explicit screenshot/log files", Items, KU_ARRAY_SIZE(Items));
}

STATIC VOID
KUTuiAppearance (
  VOID
  )
{
  STATIC CONST KU_MENU_ITEM Items[] = {
    { L"Show all settings", L"settings", 0 },
    { L"List available themes", L"themes", 1 },
    { L"Select theme", L"?theme %s|Theme number 0..5: ", 2 },
    { L"Start in TUI", L"set default tui", 3 },
    { L"Start in GUI", L"set default gui", 4 },
    { L"Mouse speed", L"?set mouse %s|Speed 1..8: ", 5 },
    { L"GUI font scale", L"?set scale %s|Scale 1..3: ", 6 },
    { L"Mouse cursor style", L"?set cursor %s|0 arrow, 1 cross, 2 dot, 3 outline: ", 7 },
    { L"Toggle scanline effect", L"?set scanlines %s|on/off: ", 8 },
    { L"Toggle animations", L"?set animations %s|on/off: ", 9 },
    { L"Toggle verbose logging", L"?set verbose %s|on/off: ", 10 },
    { L"Toggle automatic NVRAM save", L"?set autosave %s|on/off: ", 11 },
    { L"Toggle write confirmations", L"?set confirm %s|on/off: ", 12 },
    { L"Pointer protocol mode", L"?set pointer %s|auto/absolute/relative: ", 13 },
    { L"Toggle background grid", L"?set grid %s|on/off: ", 14 },
    { L"Toggle high contrast", L"?set contrast %s|on/off: ", 15 },
    { L"Toggle compact sidebar", L"?set compact %s|on/off: ", 16 },
    { L"Enable safe mode", L"set safe on", 17 },
    { L"Disable safe mode", L"set safe off", 18 },
    { L"Save settings now", L"save", 19 },
    { L"Reload saved settings", L"load", 20 },
    { L"Restore factory defaults", L"resetcfg", 21 }
  };
  KUTuiCommandMenu(L"APPEARANCE & SETTINGS", L"Six GUI themes, cursor styles, scaling, effects and persistent defaults", Items, KU_ARRAY_SIZE(Items));
}

STATIC VOID
KUTuiLogs (
  VOID
  )
{
  STATIC CONST KU_MENU_ITEM Items[] = {
    { L"View session log", L"log", 0 },
    { L"Save log to ESP", L"savelog", 1 },
    { L"Save screenshot", L"screenshot", 2 },
    { L"Command history", L"history", 3 },
    { L"Console command reference", L"help all", 4 }
  };
  KUTuiCommandMenu(L"LOGS & CAPTURE", L"Diagnostics, screenshots and command history", Items, KU_ARRAY_SIZE(Items));
}

STATIC VOID
KUTuiPower (
  VOID
  )
{
  STATIC CONST KU_MENU_ITEM Items[] = {
    { L"Cold reboot", L"reboot", 0 },
    { L"Warm reboot", L"warmreset", 1 },
    { L"Shut down QEMU", L"shutdown", 2 },
    { L"Exit K-UEFI to OVMF", L"exitapp", 3 }
  };
  KUTuiCommandMenu(L"POWER & EXIT", L"Operations use UEFI ResetSystem after confirmation", Items, KU_ARRAY_SIZE(Items));
}

VOID
KUTui (
  VOID
  )
{
  STATIC CONST KU_MENU_ITEM MainItems[] = {
    { L"System Information", L"Firmware, CPU, memory, RTC", 0 },
    { L"Devices & Buses", L"PCI, storage, network, USB, GOP", 1 },
    { L"Boot Manager", L"BootOrder, BootNext, entries, launch", 2 },
    { L"Storage & Files", L"ESP browser, HEX, copy, move, delete", 3 },
    { L"Security & NVRAM", L"Secure Boot, TPM, variables", 4 },
    { L"Diagnostics", L"Memory, disk read, device tests", 5 },
    { L"Appearance & Settings", L"Themes, mouse, safety, defaults", 6 },
    { L"Logs & Capture", L"Session log, screenshots, history", 7 },
    { L"Command Console", L"Dozens of real UEFI commands", 8 },
    { L"Graphical Interface", L"Native GOP UI and mouse", 9 },
    { L"Power & Exit", L"Reset, shutdown, return to OVMF", 10 }
  };
  UINTN Choice;
  EFI_STATUS Status;

  while (gKU.Running) {
    Choice = KURunMenu(L"MAIN SETUP", L"Neon Forge | Native UEFI | QEMU / OVMF", MainItems, KU_ARRAY_SIZE(MainItems));
    if (Choice == KU_MENU_BACK) { gKU.Running = FALSE; break; }
    if (Choice == KU_MENU_CONSOLE || Choice == 8) { KUConsole(); continue; }
    if (Choice == KU_MENU_GRAPHICS || Choice == 9) {
      Status = KUGui();
      if (Status == EFI_SUCCESS) gKU.Running = FALSE;
      continue;
    }
    switch (Choice) {
      case 0: KUTuiSystem(); break;
      case 1: KUTuiDevices(); break;
      case 2: KUTuiBoot(); break;
      case 3: KUTuiStorage(); break;
      case 4: KUTuiSecurity(); break;
      case 5: KUTuiDiagnostics(); break;
      case 6: KUTuiAppearance(); break;
      case 7: KUTuiLogs(); break;
      case 10: KUTuiPower(); break;
      default: break;
    }
  }
}

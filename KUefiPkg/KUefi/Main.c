#include <KUefi.h>

KU_APP gKU;

EFI_STATUS
EFIAPI
KUefiEntry (
  IN EFI_HANDLE        ImageHandle,
  IN EFI_SYSTEM_TABLE  *SystemTable
  )
{
  EFI_STATUS Status;
  EFI_INPUT_KEY Key;

  Status = KUInitialize(ImageHandle);
  if (EFI_ERROR(Status)) {
    Print(L"K-UEFI initialization failed: %r\n", Status);
    return Status;
  }

  gST->ConOut->ClearScreen(gST->ConOut);
  gST->ConOut->SetAttribute(gST->ConOut, EFI_TEXT_ATTR(EFI_LIGHTCYAN, EFI_BLACK));
  Print(L"\n  K-UEFI %s %s\n", K_UEFI_VERSION, K_UEFI_BUILD);
  Print(L"  QEMU / OVMF firmware workbench\n\n");
  Print(L"  TUI: arrows + Enter, F2 GUI, F8 console\n");
  Print(L"  GUI: mouse or arrows, F1 TUI, F8 console\n\n");
  Print(L"  Loading NVRAM settings... ");
  Status = KULoadSettings();
  Print(L"%r\n", Status);
  KULog(L"K-UEFI %s started", K_UEFI_VERSION);

  gBS->Stall(450000);
  KUFlushKeys();
  gKU.Running = TRUE;

  if (gKU.Settings.DefaultMode == KuModeGui) {
    Status = KUGui();
    if (Status == EFI_SUCCESS) {
      gKU.Running = FALSE;
    } else if (Status != EFI_ABORTED) {
      KULog(L"GUI unavailable: %r; using TUI", Status);
    }
  }

  while (gKU.Running) {
    KUTui();
    if (!gKU.Running) {
      break;
    }
    gST->ConOut->ClearScreen(gST->ConOut);
    Print(L"K-UEFI returned to the main dispatcher.\n");
    Print(L"Enter: TUI   G: GUI   C: console   Esc: exit\n");
    Key = KUGetKey();
    if (Key.ScanCode == SCAN_ESC) {
      gKU.Running = FALSE;
    } else if (Key.UnicodeChar == L'g' || Key.UnicodeChar == L'G') {
      KUGui();
      gKU.Running = FALSE;
    } else if (Key.UnicodeChar == L'c' || Key.UnicodeChar == L'C') {
      KUConsole();
    }
  }

  if (gKU.Settings.AutoSave) {
    KUSaveSettings();
  }
  gST->ConOut->ClearScreen(gST->ConOut);
  Print(L"K-UEFI exited. Control returned to OVMF.\n");
  return EFI_SUCCESS;
}

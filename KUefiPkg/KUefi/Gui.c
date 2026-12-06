#include <KUefi.h>
#include "font8x8_basic.h"

#define GUI_MAX_BUTTONS 48
#define GUI_ACTION_EXIT 1000

typedef struct {
  UINTN X;
  UINTN Y;
  UINTN W;
  UINTN H;
  INTN Action;
  CONST CHAR16 *Label;
} GUI_BUTTON;

STATIC UINT32 *mCanvas;
STATIC UINTN mWidth;
STATIC UINTN mHeight;
STATIC UINTN mStride;
STATIC UINTN mPage;
STATIC GUI_BUTTON mButtons[GUI_MAX_BUTTONS];
STATIC UINTN mButtonCount;
STATIC BOOLEAN mLeftWasDown;
STATIC EFI_EVENT mGuiTimer;

STATIC CONST CHAR16 *mPageNames[K_UEFI_GUI_PAGES] = {
  L"Overview", L"System", L"Devices", L"Boot Manager", L"Storage",
  L"Security", L"Diagnostics", L"Appearance", L"Advanced", L"Console", L"Power"
};

STATIC CONST CHAR16 *mPageSubtitles[K_UEFI_GUI_PAGES] = {
  L"Live virtual-machine state and quick actions",
  L"Firmware, processor, memory and ACPI / SMBIOS",
  L"PCI, block devices, network, USB, input and graphics",
  L"BootOrder, BootNext, EFI options and direct launch",
  L"ESP volumes, files, screenshots and session evidence",
  L"Secure Boot, TPM, NVRAM and safe-write controls",
  L"Nondestructive memory, disk, graphics and protocol tests",
  L"Themes, typography, pointer speed, cursor and startup mode",
  L"Pointer source, contrast, layout, logging and AuroraOS integration",
  L"A real UEFI command environment with history and help",
  L"Reset, shutdown or return control to OVMF"
};

STATIC UINT32
KUMixColor (
  IN UINT32 A,
  IN UINT32 B,
  IN UINTN Numerator,
  IN UINTN Denominator
  )
{
  UINTN Ar = (A >> 16) & 0xff;
  UINTN Ag = (A >> 8) & 0xff;
  UINTN Ab = A & 0xff;
  UINTN Br = (B >> 16) & 0xff;
  UINTN Bg = (B >> 8) & 0xff;
  UINTN Bb = B & 0xff;
  return KU_RGB((Ar * (Denominator - Numerator) + Br * Numerator) / Denominator,
                (Ag * (Denominator - Numerator) + Bg * Numerator) / Denominator,
                (Ab * (Denominator - Numerator) + Bb * Numerator) / Denominator);
}

STATIC VOID
GUIPixel (
  IN INTN X,
  IN INTN Y,
  IN UINT32 Color
  )
{
  if (X < 0 || Y < 0 || (UINTN)X >= mWidth || (UINTN)Y >= mHeight) return;
  mCanvas[(UINTN)Y * mStride + (UINTN)X] = Color;
}

STATIC VOID
GUIRect (
  IN INTN X,
  IN INTN Y,
  IN INTN W,
  IN INTN H,
  IN UINT32 Color
  )
{
  INTN X0;
  INTN Y0;
  INTN X1;
  INTN Y1;
  INTN Px;
  INTN Py;

  if (mCanvas == NULL || W <= 0 || H <= 0) return;
  X0 = X < 0 ? 0 : X;
  Y0 = Y < 0 ? 0 : Y;
  X1 = X + W > (INTN)mWidth ? (INTN)mWidth : X + W;
  Y1 = Y + H > (INTN)mHeight ? (INTN)mHeight : Y + H;
  for (Py = Y0; Py < Y1; Py++) {
    for (Px = X0; Px < X1; Px++) mCanvas[Py * mStride + Px] = Color;
  }
}

STATIC VOID
GUIFrame (
  IN INTN X,
  IN INTN Y,
  IN INTN W,
  IN INTN H,
  IN UINT32 Color
  )
{
  GUIRect(X, Y, W, 1, Color);
  GUIRect(X, Y + H - 1, W, 1, Color);
  GUIRect(X, Y, 1, H, Color);
  GUIRect(X + W - 1, Y, 1, H, Color);
}

STATIC VOID
GUIRoundFill (
  IN INTN X,
  IN INTN Y,
  IN INTN W,
  IN INTN H,
  IN INTN Radius,
  IN UINT32 Color
  )
{
  INTN Row;
  INTN Dx;
  INTN Dy;
  INTN Inset;

  if (W <= 0 || H <= 0) return;
  if (Radius < 0) Radius = 0;
  if (Radius > W / 2) Radius = W / 2;
  if (Radius > H / 2) Radius = H / 2;
  for (Row = 0; Row < H; Row++) {
    Inset = 0;
    if (Row < Radius || Row >= H - Radius) {
      Dy = Row < Radius ? Radius - Row : Row - (H - Radius) + 1;
      Dx = 0;
      while (Dx < Radius && Dx * Dx + Dy * Dy > Radius * Radius) Dx++;
      Inset = Dx;
    }
    GUIRect(X + Inset, Y + Row, W - Inset * 2, 1, Color);
  }
}

STATIC VOID
GUIPanel (
  IN INTN X,
  IN INTN Y,
  IN INTN W,
  IN INTN H,
  IN UINT32 Fill
  )
{
  CONST KU_THEME *Theme = &gKUThemes[gKU.Settings.Theme];
  GUIRoundFill(X + 5, Y + 6, W, H, 8, KUMixColor(Theme->Background, 0, 55, 100));
  GUIRoundFill(X, Y, W, H, 8, gKU.Settings.HighContrast ? Theme->Text : Theme->Border);
  GUIRoundFill(X + 1, Y + 1, W - 2, H - 2, 7, Fill);
  GUIRect(X + 12, Y + 1, W - 24, 2, KUMixColor(Fill, Theme->Accent, 18, 100));
}

VOID
KUGuiDrawText (
  IN UINTN X,
  IN UINTN Y,
  IN CONST CHAR16 *Text,
  IN UINT32 Color,
  IN UINTN Scale
  )
{
  UINTN Index;
  UINTN Row;
  UINTN Column;
  UINTN Sx;
  UINTN Sy;
  CHAR16 C;

  if (Text == NULL || Scale == 0) return;
  for (Index = 0; Text[Index] != L'\0'; Index++) {
    C = Text[Index];
    if (C > 127) C = L'?';
    for (Row = 0; Row < 8; Row++) {
      for (Column = 0; Column < 8; Column++) {
        if ((font8x8_basic[C][Row] & (1u << Column)) == 0) continue;
        for (Sy = 0; Sy < Scale; Sy++) {
          for (Sx = 0; Sx < Scale; Sx++) GUIPixel((INTN)(X + Index * 8 * Scale + Column * Scale + Sx), (INTN)(Y + Row * Scale + Sy), Color);
        }
      }
    }
  }
}

VOID
EFIAPI
KUGuiFormatText (
  IN UINTN X,
  IN UINTN Y,
  IN UINT32 Color,
  IN UINTN Scale,
  IN CONST CHAR16 *Format,
  ...
  )
{
  VA_LIST Args;
  CHAR16 Text[512];
  VA_START(Args, Format);
  UnicodeVSPrint(Text, sizeof(Text), Format, Args);
  VA_END(Args);
  KUGuiDrawText(X, Y, Text, Color, Scale);
}

STATIC UINTN
GUITextWidth (
  IN CONST CHAR16 *Text,
  IN UINTN Scale
  )
{
  return StrLen(Text) * 8 * Scale;
}

STATIC VOID
GUITextCentered (
  IN INTN X,
  IN INTN Y,
  IN INTN W,
  IN CONST CHAR16 *Text,
  IN UINT32 Color,
  IN UINTN Scale
  )
{
  UINTN TextWidth;
  INTN Px;
  TextWidth = GUITextWidth(Text, Scale);
  Px = X + (W - (INTN)TextWidth) / 2;
  if (Px < X + 4) Px = X + 4;
  KUGuiDrawText((UINTN)Px, (UINTN)Y, Text, Color, Scale);
}

STATIC INTN
GUIRegisterButton (
  IN INTN X,
  IN INTN Y,
  IN INTN W,
  IN INTN H,
  IN CONST CHAR16 *Label,
  IN INTN Action,
  IN BOOLEAN Accent
  )
{
  CONST KU_THEME *Theme = &gKUThemes[gKU.Settings.Theme];
  BOOLEAN Hover;
  UINT32 Fill;
  UINTN Scale;

  if (mButtonCount < GUI_MAX_BUTTONS) {
    mButtons[mButtonCount].X = X;
    mButtons[mButtonCount].Y = Y;
    mButtons[mButtonCount].W = W;
    mButtons[mButtonCount].H = H;
    mButtons[mButtonCount].Action = Action;
    mButtons[mButtonCount].Label = Label;
    mButtonCount++;
  }
  Hover = gKU.MouseX >= (UINTN)X && gKU.MouseX < (UINTN)(X + W) && gKU.MouseY >= (UINTN)Y && gKU.MouseY < (UINTN)(Y + H);
  Fill = Accent ? KUMixColor(Theme->PanelAlt, Theme->Accent, Hover ? 62 : 34, 100) : KUMixColor(Theme->PanelAlt, Theme->Accent2, Hover ? 28 : 7, 100);
  GUIRoundFill(X, Y + 3, W, H, 6, KUMixColor(Theme->Background, 0, 45, 100));
  GUIRoundFill(X, Y, W, H, 6, Hover ? Theme->Accent : (gKU.Settings.HighContrast ? Theme->Muted : Theme->Border));
  GUIRoundFill(X + 1, Y + 1, W - 2, H - 2, 5, Fill);
  if (Hover) GUIRoundFill(X + 1, Y + 1, 4, H - 2, 2, Theme->Accent);
  Scale = gKU.Settings.FontScale;
  if (GUITextWidth(Label, Scale) + 16 > (UINTN)W) Scale = 1;
  GUITextCentered(X + 5, Y + (H - (INTN)(8 * Scale)) / 2, W - 10, Label, Theme->Text, Scale);
  return Action;
}

STATIC BOOLEAN
GUIInRect (
  IN UINTN X,
  IN UINTN Y,
  IN INTN Rx,
  IN INTN Ry,
  IN INTN Rw,
  IN INTN Rh
  )
{
  return (INTN)X >= Rx && (INTN)X < Rx + Rw && (INTN)Y >= Ry && (INTN)Y < Ry + Rh;
}

STATIC VOID
GUICard (
  IN INTN X,
  IN INTN Y,
  IN INTN W,
  IN INTN H,
  IN CONST CHAR16 *Label,
  IN CONST CHAR16 *Value,
  IN UINT32 Accent
  )
{
  CONST KU_THEME *Theme = &gKUThemes[gKU.Settings.Theme];
  UINTN Scale;
  Scale = gKU.Settings.FontScale;
  while (Scale > 1 && GUITextWidth(Value, Scale) + 56 > (UINTN)W) Scale--;
  GUIPanel(X, Y, W, H, Theme->Panel);
  GUIRoundFill(X + 14, Y + 14, 4, H - 28, 2, Accent);
  KUGuiDrawText(X + 28, Y + 14, Label, Theme->Muted, 1);
  KUGuiDrawText(X + 28, Y + H / 2 - (INTN)(4 * Scale), Value, Theme->Text, Scale);
}

STATIC VOID
GUISectionTitle (
  IN INTN X,
  IN INTN Y,
  IN CONST CHAR16 *Text
  )
{
  CONST KU_THEME *Theme = &gKUThemes[gKU.Settings.Theme];
  GUIRect(X, Y + 3, 4, 14, Theme->Accent);
  KUGuiDrawText(X + 14, Y, Text, Theme->Text, gKU.Settings.FontScale);
}

STATIC VOID
GUIPresent (
  VOID
  )
{
  UINT32 *Frame;
  UINTN X;
  UINTN Y;
  UINT32 Pixel;
  UINT32 Native;
  BOOLEAN Bgr;

  if (gKU.Gop == NULL || mCanvas == NULL) return;
  Frame = (UINT32 *)(UINTN)gKU.Gop->Mode->FrameBufferBase;
  Bgr = gKU.Gop->Mode->Info->PixelFormat == PixelRedGreenBlueReserved8BitPerColor;
  for (Y = 0; Y < mHeight; Y++) {
    for (X = 0; X < mWidth; X++) {
      Pixel = mCanvas[Y * mStride + X];
      if (gKU.Settings.ShowScanlines && (Y & 1)) {
        Pixel = KU_RGB(((Pixel >> 16) & 0xff) * 7 / 8, ((Pixel >> 8) & 0xff) * 7 / 8, (Pixel & 0xff) * 7 / 8);
      }
      if (Bgr) {
        Native = (Pixel & 0xff00ff00u) | ((Pixel >> 16) & 0xff) | ((Pixel & 0xff) << 16);
      } else {
        Native = Pixel;
      }
      Frame[Y * gKU.Gop->Mode->Info->PixelsPerScanLine + X] = Native;
    }
  }
}

STATIC VOID
GUICursor (
  VOID
  )
{
  CONST KU_THEME *Theme = &gKUThemes[gKU.Settings.Theme];
  INTN X;
  INTN Y;
  INTN Index;

  X = (INTN)gKU.MouseX;
  Y = (INTN)gKU.MouseY;
  switch (gKU.Settings.CursorStyle) {
    case 1:
      for (Index = -10; Index <= 10; Index++) {
        GUIPixel(X + Index, Y, Theme->Accent);
        GUIPixel(X, Y + Index, Theme->Accent);
      }
      GUIPixel(X + 1, Y, Theme->Text);
      GUIPixel(X, Y + 1, Theme->Text);
      break;
    case 2:
      for (Index = -5; Index <= 5; Index++) {
        GUIPixel(X + Index, Y - 5, Theme->Accent); GUIPixel(X + Index, Y + 5, Theme->Accent);
        GUIPixel(X - 5, Y + Index, Theme->Accent); GUIPixel(X + 5, Y + Index, Theme->Accent);
      }
      GUIRect(X - 2, Y - 2, 5, 5, Theme->Text);
      break;
    case 3:
      for (Index = 0; Index < 15; Index++) {
        GUIPixel(X + Index / 2, Y + Index, Theme->Text);
        GUIPixel(X + Index / 2 + 1, Y + Index, Theme->Accent);
      }
      for (Index = 0; Index < 9; Index++) GUIPixel(X + Index, Y + Index, Theme->Text);
      break;
    default:
      for (Index = 0; Index < 16; Index++) {
        GUIRect(X, Y + Index, Index < 10 ? Index / 2 + 2 : 16 - Index, 1, Theme->Text);
        GUIPixel(X, Y + Index, Theme->Accent);
        GUIPixel(X + (Index < 10 ? Index / 2 + 1 : 15 - Index), Y + Index, Theme->Accent);
      }
      break;
  }
}

STATIC EFI_STATUS
GUISetBestMode (
  VOID
  )
{
  UINTN Index;
  UINTN Best;
  UINTN Size;
  UINT64 BestPixels;
  UINT64 Pixels;
  BOOLEAN BestWide;
  BOOLEAN Wide;
  EFI_GRAPHICS_OUTPUT_MODE_INFORMATION *Info;

  if (gKU.Gop == NULL) return EFI_UNSUPPORTED;
  Best = gKU.Gop->Mode->MaxMode;
  BestPixels = 0;
  BestWide = FALSE;
  for (Index = 0; Index < gKU.Gop->Mode->MaxMode; Index++) {
    if (EFI_ERROR(gKU.Gop->QueryMode(gKU.Gop, Index, &Size, &Info))) continue;
    Pixels = (UINT64)Info->HorizontalResolution * Info->VerticalResolution;
    Wide = (UINT64)Info->HorizontalResolution * 9 == (UINT64)Info->VerticalResolution * 16;
    if (Info->HorizontalResolution >= 800 && Info->VerticalResolution >= 600 && Pixels <= 1920ULL * 1080ULL &&
        (Info->PixelFormat == PixelBlueGreenRedReserved8BitPerColor || Info->PixelFormat == PixelRedGreenBlueReserved8BitPerColor) &&
        (Best == gKU.Gop->Mode->MaxMode || (Wide && !BestWide) || (Wide == BestWide && Pixels > BestPixels))) {
      Best = Index;
      BestPixels = Pixels;
      BestWide = Wide;
    }
    FreePool(Info);
  }
  if (Best == gKU.Gop->Mode->MaxMode) return EFI_UNSUPPORTED;
  if (Best == gKU.Gop->Mode->Mode) return EFI_SUCCESS;
  return gKU.Gop->SetMode(gKU.Gop, Best);
}

STATIC EFI_STATUS
GUIAllocate (
  VOID
  )
{
  if (mCanvas != NULL) { FreePool(mCanvas); mCanvas = NULL; }
  mWidth = gKU.Gop->Mode->Info->HorizontalResolution;
  mHeight = gKU.Gop->Mode->Info->VerticalResolution;
  mStride = gKU.Gop->Mode->Info->PixelsPerScanLine;
  mCanvas = AllocatePool(mStride * mHeight * sizeof(UINT32));
  if (mCanvas == NULL) return EFI_OUT_OF_RESOURCES;
  if (gKU.MouseX >= mWidth) gKU.MouseX = mWidth / 2;
  if (gKU.MouseY >= mHeight) gKU.MouseY = mHeight / 2;
  return EFI_SUCCESS;
}

STATIC VOID
GUIDrawBase (
  VOID
  )
{
  CONST KU_THEME *Theme = &gKUThemes[gKU.Settings.Theme];
  UINTN Index;
  UINTN ItemHeight;
  UINTN Y;
  UINTN X;
  EFI_TIME Time;

  mButtonCount = 0;
  for (Y = 0; Y < mHeight; Y++) {
    GUIRect(0, Y, mWidth, 1, KUMixColor(Theme->Background, Theme->PanelAlt, (UINTN)(Y * 16 / (mHeight ? mHeight : 1)), 100));
  }
  if (gKU.Settings.ShowGrid) {
    for (X = 0; X < mWidth; X += 32) GUIRect(X, 64, 1, mHeight - 98, KUMixColor(Theme->Background, Theme->Border, 22, 100));
    for (Y = 64; Y < mHeight - 34; Y += 32) GUIRect(218, Y, mWidth - 218, 1, KUMixColor(Theme->Background, Theme->Border, 22, 100));
  }
  GUIRect(0, 0, mWidth, 64, Theme->Panel);
  GUIRect(0, 63, mWidth, 1, Theme->Border);
  GUIRoundFill(20, 14, 38, 38, 9, Theme->Accent);
  GUIRoundFill(23, 17, 32, 32, 7, KUMixColor(Theme->Accent, Theme->Accent2, 18, 100));
  KUGuiDrawText(30, 23, L"K", Theme->Background, 2);
  KUGuiDrawText(70, 12, L"K-UEFI", Theme->Text, gKU.Settings.FontScale + 1 > 3 ? 3 : gKU.Settings.FontScale + 1);
  KUGuiFormatText(72, 42, Theme->Muted, 1, L"%s / NATIVE UEFI", gKUThemes[gKU.Settings.Theme].Name);
  if (!EFI_ERROR(gRT->GetTime(&Time, NULL)) && Time.Year >= 1970 &&
      Time.Month >= 1 && Time.Month <= 12 && Time.Day >= 1 && Time.Day <= 31 &&
      Time.Hour <= 23 && Time.Minute <= 59 && Time.Second <= 59) {
    KUGuiFormatText(mWidth - 174, 17, Theme->Text, 1, L"%04u-%02u-%02u", Time.Year, Time.Month, Time.Day);
    KUGuiFormatText(mWidth - 174, 38, Theme->Accent, 1, L"%02u:%02u:%02u UTC", Time.Hour, Time.Minute, Time.Second);
  } else {
    KUGuiDrawText(mWidth - 174, 27, L"RTC UNAVAILABLE", Theme->Warn, 1);
  }
  KUGuiDrawText(mWidth - 68, 27, L"LIVE", Theme->Good, 1);

  GUIRect(0, 64, 218, mHeight - 98, Theme->Panel);
  GUIRect(217, 64, 1, mHeight - 98, Theme->Border);
  ItemHeight = (mHeight - 140) / K_UEFI_GUI_PAGES;
  if (ItemHeight < 34) ItemHeight = 34;
  if (ItemHeight > (gKU.Settings.CompactSidebar ? 40U : 52U)) ItemHeight = gKU.Settings.CompactSidebar ? 40U : 52U;
  for (Index = 0; Index < K_UEFI_GUI_PAGES; Index++) {
    Y = 76 + Index * ItemHeight;
    if (Index == mPage) {
      GUIRoundFill(10, Y, 198, ItemHeight - 4, 6, KUMixColor(Theme->PanelAlt, Theme->Accent, 30, 100));
      GUIRoundFill(10, Y, 4, ItemHeight - 4, 2, Theme->Accent);
    } else if (GUIInRect(gKU.MouseX, gKU.MouseY, 10, Y, 198, ItemHeight - 4)) {
      GUIRect(10, Y, 198, ItemHeight - 4, Theme->PanelAlt);
    }
    if (mButtonCount < GUI_MAX_BUTTONS) {
      mButtons[mButtonCount].X = 10;
      mButtons[mButtonCount].Y = Y;
      mButtons[mButtonCount].W = 198;
      mButtons[mButtonCount].H = ItemHeight - 4;
      mButtons[mButtonCount].Action = 2000 + (INTN)Index;
      mButtons[mButtonCount].Label = mPageNames[Index];
      mButtonCount++;
    }
    KUGuiFormatText(22, Y + 8, Index == mPage ? Theme->Accent : Theme->Muted, 1, L"%02u", Index + 1);
    KUGuiDrawText(52, Y + 8, mPageNames[Index], Index == mPage ? Theme->Text : Theme->Muted, 1);
  }

  GUIRect(218, mHeight - 34, mWidth - 218, 34, Theme->Panel);
  GUIRect(218, mHeight - 35, mWidth - 218, 1, Theme->Border);
  KUGuiDrawText(236, mHeight - 22, L"F1 TUI   F8 CONSOLE   ARROWS PAGES   CTRL+ALT+F FULLSCREEN", Theme->Muted, 1);
  KUGuiDrawText(mWidth - 184, mHeight - 22, gKU.Pointer || gKU.AbsPointer ? L"POINTER ONLINE" : L"KEYBOARD MODE", gKU.Pointer || gKU.AbsPointer ? Theme->Good : Theme->Warn, 1);

  KUGuiDrawText(244, 87, mPageNames[mPage], Theme->Text, gKU.Settings.FontScale + 1 > 3 ? 3 : gKU.Settings.FontScale + 1);
  KUGuiDrawText(246, 119, mPageSubtitles[mPage], Theme->Muted, 1);
  GUIRect(244, 140, mWidth - 268, 1, Theme->Border);
}

STATIC VOID
GUIDrawOverview (
  VOID
  )
{
  CONST KU_THEME *Theme = &gKUThemes[gKU.Settings.Theme];
  CHAR16 Memory[64];
  CHAR16 Value[128];
  INTN X;
  INTN Y;
  INTN W;

  X = 244;
  Y = 160;
  W = (INTN)(mWidth - 280) / 2;
  KUFormatSize(KUMemoryTotal(), Memory, sizeof(Memory));
  UnicodeSPrint(Value, sizeof(Value), L"%u x %u", gKU.Gop->Mode->Info->HorizontalResolution, gKU.Gop->Mode->Info->VerticalResolution);
  GUICard(X, Y, W - 8, 82, L"GRAPHICS OUTPUT", Value, Theme->Accent);
  GUICard(X + W + 8, Y, W - 8, 82, L"MAPPED MEMORY", Memory, Theme->Accent2);
  UnicodeSPrint(Value, sizeof(Value), L"%u functions / %u filesystems", KUProtocolCount(&gEfiPciIoProtocolGuid), KUProtocolCount(&gEfiSimpleFileSystemProtocolGuid));
  GUICard(X, Y + 96, W - 8, 82, L"VIRTUAL HARDWARE", Value, Theme->Good);
  UnicodeSPrint(Value, sizeof(Value), L"%s / %s", gKU.Settings.SafeMode ? L"SAFE" : L"UNLOCKED", gKUThemes[gKU.Settings.Theme].Name);
  GUICard(X + W + 8, Y + 96, W - 8, 82, L"CURRENT PROFILE", Value, Theme->Warn);
  GUISectionTitle(X, Y + 202, L"Quick launch");
  GUIRegisterButton(X, Y + 232, W - 8, 40, L"System status", 1, TRUE);
  GUIRegisterButton(X + W + 8, Y + 232, W - 8, 40, L"Open command console", 80, TRUE);
  GUIRegisterButton(X, Y + 282, W - 8, 40, L"Boot Manager", 20, FALSE);
  GUIRegisterButton(X + W + 8, Y + 282, W - 8, 40, L"Run diagnostics", 50, FALSE);
  GUIRegisterButton(X, Y + 332, W - 8, 40, L"Browse current ESP", 31, FALSE);
  GUIRegisterButton(X + W + 8, Y + 332, W - 8, 40, L"Capture screenshot", 32, FALSE);
  KUGuiDrawText(X, mHeight - 64, L"All readings are queried from the running UEFI environment.", Theme->Muted, 1);
}

STATIC VOID
GUIDrawSystem (
  VOID
  )
{
  CONST KU_THEME *Theme = &gKUThemes[gKU.Settings.Theme];
  INTN X;
  INTN Y;
  INTN W;
  CHAR16 Size[64];

  X = 244;
  Y = 162;
  W = (INTN)(mWidth - 280) / 2;
  KUFormatSize(KUMemoryTotal(), Size, sizeof(Size));
  GUICard(X, Y, W - 8, 76, L"FIRMWARE VENDOR", gST->FirmwareVendor, Theme->Accent);
  GUICard(X + W + 8, Y, W - 8, 76, L"UEFI REVISION", L"Live system table", Theme->Accent2);
  GUICard(X, Y + 88, W - 8, 76, L"MEMORY MAP", Size, Theme->Good);
  GUICard(X + W + 8, Y + 88, W - 8, 76, L"CONFIG TABLES", L"ACPI / SMBIOS", Theme->Warn);
  GUIRegisterButton(X, Y + 184, W - 8, 38, L"Firmware details", 2, FALSE);
  GUIRegisterButton(X + W + 8, Y + 184, W - 8, 38, L"Processor / CPUID", 3, FALSE);
  GUIRegisterButton(X, Y + 232, W - 8, 38, L"Memory allocation", 4, FALSE);
  GUIRegisterButton(X + W + 8, Y + 232, W - 8, 38, L"Complete memory map", 5, FALSE);
  GUIRegisterButton(X, Y + 280, W - 8, 38, L"ACPI / SMBIOS tables", 6, FALSE);
  GUIRegisterButton(X + W + 8, Y + 280, W - 8, 38, L"Virtual RTC", 7, FALSE);
  GUIRegisterButton(X, Y + 328, W - 8, 38, L"TPM capability", 9, FALSE);
  GUIRegisterButton(X + W + 8, Y + 328, W - 8, 38, L"Save system evidence", 33, FALSE);
}

STATIC VOID
GUIDrawDevices (
  VOID
  )
{
  CONST KU_THEME *Theme = &gKUThemes[gKU.Settings.Theme];
  INTN X;
  INTN Y;
  INTN W;
  CHAR16 Text[128];

  X = 244;
  Y = 162;
  W = (INTN)(mWidth - 280) / 2;
  UnicodeSPrint(Text, sizeof(Text), L"%u PCI functions", KUProtocolCount(&gEfiPciIoProtocolGuid));
  GUICard(X, Y, W - 8, 76, L"PCI I/O", Text, Theme->Accent);
  UnicodeSPrint(Text, sizeof(Text), L"%u block / %u disk", KUProtocolCount(&gEfiBlockIoProtocolGuid), KUProtocolCount(&gEfiDiskIoProtocolGuid));
  GUICard(X + W + 8, Y, W - 8, 76, L"STORAGE", Text, Theme->Accent2);
  UnicodeSPrint(Text, sizeof(Text), L"%u SNP / %u USB I/O", KUProtocolCount(&gEfiSimpleNetworkProtocolGuid), KUProtocolCount(&gEfiUsbIoProtocolGuid));
  GUICard(X, Y + 88, W - 8, 76, L"NETWORK AND USB", Text, Theme->Good);
  UnicodeSPrint(Text, sizeof(Text), L"Mode %u / %u modes", gKU.Gop->Mode->Mode, gKU.Gop->Mode->MaxMode);
  GUICard(X + W + 8, Y + 88, W - 8, 76, L"GRAPHICS", Text, Theme->Warn);
  GUIRegisterButton(X, Y + 184, W - 8, 38, L"PCI configuration", 10, FALSE);
  GUIRegisterButton(X + W + 8, Y + 184, W - 8, 38, L"Block media", 11, FALSE);
  GUIRegisterButton(X, Y + 232, W - 8, 38, L"Network interfaces", 12, FALSE);
  GUIRegisterButton(X + W + 8, Y + 232, W - 8, 38, L"USB / pointer", 13, FALSE);
  GUIRegisterButton(X, Y + 280, W - 8, 38, L"All GOP modes", 14, FALSE);
  GUIRegisterButton(X + W + 8, Y + 280, W - 8, 38, L"Cycle GOP mode", 18, TRUE);
  GUIRegisterButton(X, Y + 328, W - 8, 38, L"Input details", 15, FALSE);
  GUIRegisterButton(X + W + 8, Y + 328, W - 8, 38, L"Protocol overview", 16, FALSE);
}

STATIC VOID
GUIDrawBoot (
  VOID
  )
{
  CONST KU_THEME *Theme = &gKUThemes[gKU.Settings.Theme];
  INTN X;
  INTN Y;
  INTN W;
  UINTN Size;
  UINT32 Attributes;
  EFI_STATUS Status;
  UINT16 Next;
  CHAR16 Text[128];

  X = 244;
  Y = 162;
  W = (INTN)(mWidth - 280) / 2;
  Size = 0;
  Status = gRT->GetVariable(L"BootOrder", &gEfiGlobalVariableGuid, &Attributes, &Size, NULL);
  UnicodeSPrint(Text, sizeof(Text), L"%u persistent options", Status == EFI_BUFFER_TOO_SMALL ? Size / 2 : 0);
  GUICard(X, Y, W - 8, 76, L"BOOT ORDER", Text, Theme->Accent);
  Size = sizeof(Next);
  Next = 0;
  Status = gRT->GetVariable(L"BootNext", &gEfiGlobalVariableGuid, &Attributes, &Size, &Next);
  UnicodeSPrint(Text, sizeof(Text), L"%s", !EFI_ERROR(Status) ? L"Configured" : L"Not configured");
  GUICard(X + W + 8, Y, W - 8, 76, L"ONE-SHOT BOOT NEXT", Text, Theme->Accent2);
  GUICard(X, Y + 88, W - 8, 76, L"WRITE PROTECTION", gKU.Settings.SafeMode ? L"Safe mode enabled" : L"Unlocked", gKU.Settings.SafeMode ? Theme->Good : Theme->Warn);
  GUICard(X + W + 8, Y + 88, W - 8, 76, L"INTEGRATED SYSTEM", L"AuroraOS / Linux / EFI payloads", Theme->Warn);
  GUIRegisterButton(X, Y + 184, W - 8, 38, L"Read all boot entries", 20, TRUE);
  GUIRegisterButton(X + W + 8, Y + 184, W - 8, 38, L"Launch AuroraOS", 120, TRUE);
  GUIRegisterButton(X, Y + 232, W - 8, 38, L"BootNext = first option", 21, FALSE);
  GUIRegisterButton(X + W + 8, Y + 232, W - 8, 38, L"Launch first option", 25, FALSE);
  GUIRegisterButton(X, Y + 280, W - 8, 38, L"Register K-UEFI payload", 23, FALSE);
  GUIRegisterButton(X + W + 8, Y + 280, W - 8, 38, L"Register AuroraOS", 121, FALSE);
  GUIRegisterButton(X, Y + 328, W - 8, 38, L"Run default EFI payload", 26, FALSE);
  GUIRegisterButton(X + W + 8, Y + 328, W - 8, 38, L"NVRAM settings", 43, FALSE);
}

STATIC VOID
GUIDrawStorage (
  VOID
  )
{
  CONST KU_THEME *Theme = &gKUThemes[gKU.Settings.Theme];
  INTN X;
  INTN Y;
  INTN W;
  CHAR16 Text[128];

  X = 244;
  Y = 162;
  W = (INTN)(mWidth - 280) / 2;
  UnicodeSPrint(Text, sizeof(Text), L"fs%u:%s", gKU.FsIndex, gKU.Cwd);
  GUICard(X, Y, W * 2 + 8, 76, L"ACTIVE FILESYSTEM", Text, Theme->Accent);
  UnicodeSPrint(Text, sizeof(Text), L"%u volumes / %u block handles", KUProtocolCount(&gEfiSimpleFileSystemProtocolGuid), KUProtocolCount(&gEfiBlockIoProtocolGuid));
  GUICard(X, Y + 88, W - 8, 76, L"DISCOVERED MEDIA", Text, Theme->Accent2);
  GUICard(X + W + 8, Y + 88, W - 8, 76, L"CAPTURE FORMAT", L"32-bit BMP / ASCII log", Theme->Good);
  GUIRegisterButton(X, Y + 184, W - 8, 38, L"Volume inventory", 30, FALSE);
  GUIRegisterButton(X + W + 8, Y + 184, W - 8, 38, L"List current directory", 31, FALSE);
  GUIRegisterButton(X, Y + 232, W - 8, 38, L"Block device details", 11, FALSE);
  GUIRegisterButton(X + W + 8, Y + 232, W - 8, 38, L"Read-only disk test", 52, FALSE);
  GUIRegisterButton(X, Y + 280, W - 8, 38, L"Save GOP screenshot", 32, TRUE);
  GUIRegisterButton(X + W + 8, Y + 280, W - 8, 38, L"Save session log", 33, FALSE);
  KUGuiDrawText(X, Y + 340, L"Advanced file operations are available in the console: HELP CAT / WRITE / CP / MV / RM", Theme->Muted, 1);
}

STATIC VOID
GUIDrawSecurity (
  VOID
  )
{
  CONST KU_THEME *Theme = &gKUThemes[gKU.Settings.Theme];
  INTN X;
  INTN Y;
  INTN W;
  UINT8 SecureBoot;
  UINTN Size;
  UINT32 Attributes;
  EFI_STATUS Status;

  X = 244;
  Y = 162;
  W = (INTN)(mWidth - 280) / 2;
  Size = sizeof(SecureBoot);
  SecureBoot = 0;
  Status = gRT->GetVariable(L"SecureBoot", &gEfiGlobalVariableGuid, &Attributes, &Size, &SecureBoot);
  GUICard(X, Y, W - 8, 76, L"SECURE BOOT", EFI_ERROR(Status) ? L"Not reported" : (SecureBoot ? L"Enabled" : L"Disabled"), EFI_ERROR(Status) ? Theme->Muted : (SecureBoot ? Theme->Good : Theme->Warn));
  GUICard(X + W + 8, Y, W - 8, 76, L"K-UEFI SAFE MODE", gKU.Settings.SafeMode ? L"Enabled" : L"Disabled", gKU.Settings.SafeMode ? Theme->Good : Theme->Bad);
  GUICard(X, Y + 88, W - 8, 76, L"WRITE CONFIRMATIONS", gKU.Settings.ConfirmWrites ? L"Required" : L"Disabled", Theme->Accent);
  GUICard(X + W + 8, Y + 88, W - 8, 76, L"PRIVATE NVRAM GUID", L"6C3F92A1-...-10EF", Theme->Accent2);
  GUIRegisterButton(X, Y + 184, W - 8, 38, L"Secure Boot and keys", 40, FALSE);
  GUIRegisterButton(X + W + 8, Y + 184, W - 8, 38, L"TPM / TCG2", 41, FALSE);
  GUIRegisterButton(X, Y + 232, W - 8, 38, L"Enumerate NVRAM", 42, FALSE);
  GUIRegisterButton(X + W + 8, Y + 232, W - 8, 38, L"Safety configuration", 43, FALSE);
  GUIRegisterButton(X, Y + 280, W - 8, 38, gKU.Settings.SafeMode ? L"Disable safe mode" : L"Enable safe mode", 44, TRUE);
  GUIRegisterButton(X + W + 8, Y + 280, W - 8, 38, L"Toggle confirmations", 45, FALSE);
  GUIRegisterButton(X, Y + 328, W - 8, 38, L"Save configuration", 70, FALSE);
  GUIRegisterButton(X + W + 8, Y + 328, W - 8, 38, L"Session log", 46, FALSE);
}

STATIC VOID
GUIDrawDiagnostics (
  VOID
  )
{
  CONST KU_THEME *Theme = &gKUThemes[gKU.Settings.Theme];
  INTN X;
  INTN Y;
  INTN W;

  X = 244;
  Y = 162;
  W = (INTN)(mWidth - 280) / 2;
  GUICard(X, Y, W - 8, 76, L"MEMORY TEST", L"16 MiB set + copy", Theme->Accent);
  GUICard(X + W + 8, Y, W - 8, 76, L"DISK TEST", L"Read LBA0 only", Theme->Accent2);
  GUICard(X, Y + 88, W - 8, 76, L"TEST POLICY", L"Nondestructive", Theme->Good);
  GUICard(X + W + 8, Y + 88, W - 8, 76, L"EVIDENCE", L"BMP + session log", Theme->Warn);
  GUIRegisterButton(X, Y + 184, W - 8, 38, L"Full diagnostic suite", 50, TRUE);
  GUIRegisterButton(X + W + 8, Y + 184, W - 8, 38, L"Memory benchmark", 51, FALSE);
  GUIRegisterButton(X, Y + 232, W - 8, 38, L"Disk read benchmark", 52, FALSE);
  GUIRegisterButton(X + W + 8, Y + 232, W - 8, 38, L"PCI enumeration", 53, FALSE);
  GUIRegisterButton(X, Y + 280, W - 8, 38, L"Graphics capability", 54, FALSE);
  GUIRegisterButton(X + W + 8, Y + 280, W - 8, 38, L"Capture evidence", 32, FALSE);
  GUIRegisterButton(X, Y + 328, W - 8, 38, L"Save diagnostic log", 33, FALSE);
  GUIRegisterButton(X + W + 8, Y + 328, W - 8, 38, L"View session log", 46, FALSE);
}

STATIC VOID
GUIDrawAppearance (
  VOID
  )
{
  CONST KU_THEME *Theme = &gKUThemes[gKU.Settings.Theme];
  INTN X;
  INTN Y;
  INTN W;
  UINTN Index;
  CHAR16 Text[128];

  X = 244;
  Y = 162;
  W = (INTN)(mWidth - 280) / 3;
  for (Index = 0; Index < K_UEFI_THEME_COUNT; Index++) {
    INTN Bx = X + (INTN)(Index % 3) * W;
    INTN By = Y + (INTN)(Index / 3) * 64;
    GUIRegisterButton(Bx, By, W - 8, 52, gKUThemes[Index].Name, 100 + (INTN)Index, Index == gKU.Settings.Theme);
    GUIRect(Bx + W - 32, By + 13, 16, 26, gKUThemes[Index].Accent);
  }
  Y += 142;
  UnicodeSPrint(Text, sizeof(Text), L"Mouse speed: %u", gKU.Settings.MouseSpeed);
  GUIRegisterButton(X, Y, W - 8, 38, L"Mouse -", 62, FALSE);
  GUIRegisterButton(X + W, Y, W - 8, 38, Text, 0, FALSE);
  GUIRegisterButton(X + W * 2, Y, W - 8, 38, L"Mouse +", 63, FALSE);
  UnicodeSPrint(Text, sizeof(Text), L"Font scale: %u", gKU.Settings.FontScale);
  GUIRegisterButton(X, Y + 48, W - 8, 38, Text, 64, FALSE);
  UnicodeSPrint(Text, sizeof(Text), L"Cursor style: %u", gKU.Settings.CursorStyle);
  GUIRegisterButton(X + W, Y + 48, W - 8, 38, Text, 65, FALSE);
  UnicodeSPrint(Text, sizeof(Text), L"Scanlines: %s", KUBoolean(gKU.Settings.ShowScanlines));
  GUIRegisterButton(X + W * 2, Y + 48, W - 8, 38, Text, 66, FALSE);
  GUIRegisterButton(X, Y + 96, W - 8, 38, gKU.Settings.DefaultMode == KuModeTui ? L"Default: TUI" : L"Start in TUI", 68, FALSE);
  GUIRegisterButton(X + W, Y + 96, W - 8, 38, gKU.Settings.DefaultMode == KuModeGui ? L"Default: GUI" : L"Start in GUI", 69, TRUE);
  UnicodeSPrint(Text, sizeof(Text), L"Animations: %s", KUBoolean(gKU.Settings.Animations));
  GUIRegisterButton(X + W * 2, Y + 96, W - 8, 38, Text, 67, FALSE);
  GUIRegisterButton(X, Y + 144, W - 8, 38, L"Save to NVRAM", 70, TRUE);
  GUIRegisterButton(X + W, Y + 144, W - 8, 38, L"Factory defaults", 71, FALSE);
  KUGuiDrawText(X + W * 2, Y + 154, L"Changes are live.", Theme->Muted, 1);
}

STATIC VOID
GUIDrawAdvanced (
  VOID
  )
{
  CONST KU_THEME *Theme = &gKUThemes[gKU.Settings.Theme];
  INTN X;
  INTN Y;
  INTN W;
  CHAR16 Text[128];

  X = 244;
  Y = 162;
  W = (INTN)(mWidth - 280) / 3;
  UnicodeSPrint(Text, sizeof(Text), L"Pointer: %s / speed %u", gKU.Settings.PointerMode == 1 ? L"absolute" : (gKU.Settings.PointerMode == 2 ? L"relative" : L"auto"), gKU.Settings.MouseSpeed);
  GUICard(X, Y, W * 2 - 8, 76, L"INPUT PIPELINE", Text, Theme->Accent);
  GUICard(X + W * 2, Y, W - 8, 76, L"SETTINGS REVISION", L"4 / NVRAM", Theme->Accent2);
  GUICard(X, Y + 88, W * 2 - 8, 76, L"AURORAOS PAYLOAD", L"\\EFI\\AuroraOS\\AuroraOS.efi", Theme->Good);
  GUICard(X + W * 2, Y + 88, W - 8, 76, L"FULLSCREEN", L"Ctrl+Alt+F", Theme->Warn);

  UnicodeSPrint(Text, sizeof(Text), L"Pointer: %s", gKU.Settings.PointerMode == 1 ? L"Absolute" : (gKU.Settings.PointerMode == 2 ? L"Relative" : L"Auto"));
  GUIRegisterButton(X, Y + 184, W - 8, 38, Text, 110, FALSE);
  UnicodeSPrint(Text, sizeof(Text), L"Grid: %s", KUBoolean(gKU.Settings.ShowGrid));
  GUIRegisterButton(X + W, Y + 184, W - 8, 38, Text, 111, FALSE);
  UnicodeSPrint(Text, sizeof(Text), L"Contrast: %s", KUBoolean(gKU.Settings.HighContrast));
  GUIRegisterButton(X + W * 2, Y + 184, W - 8, 38, Text, 112, FALSE);
  UnicodeSPrint(Text, sizeof(Text), L"Compact sidebar: %s", KUBoolean(gKU.Settings.CompactSidebar));
  GUIRegisterButton(X, Y + 232, W - 8, 38, Text, 113, FALSE);
  UnicodeSPrint(Text, sizeof(Text), L"Autosave: %s", KUBoolean(gKU.Settings.AutoSave));
  GUIRegisterButton(X + W, Y + 232, W - 8, 38, Text, 114, FALSE);
  UnicodeSPrint(Text, sizeof(Text), L"Verbose log: %s", KUBoolean(gKU.Settings.VerboseLog));
  GUIRegisterButton(X + W * 2, Y + 232, W - 8, 38, Text, 115, FALSE);
  UnicodeSPrint(Text, sizeof(Text), L"Scanlines: %s", KUBoolean(gKU.Settings.ShowScanlines));
  GUIRegisterButton(X, Y + 280, W - 8, 38, Text, 66, FALSE);
  UnicodeSPrint(Text, sizeof(Text), L"Animations: %s", KUBoolean(gKU.Settings.Animations));
  GUIRegisterButton(X + W, Y + 280, W - 8, 38, Text, 67, FALSE);
  GUIRegisterButton(X + W * 2, Y + 280, W - 8, 38, L"Save to NVRAM", 70, TRUE);
  GUIRegisterButton(X, Y + 328, W * 2 - 8, 38, L"Launch AuroraOS", 120, TRUE);
  GUIRegisterButton(X + W * 2, Y + 328, W - 8, 38, L"Factory defaults", 71, FALSE);
}

STATIC VOID
GUIDrawConsole (
  VOID
  )
{
  CONST KU_THEME *Theme = &gKUThemes[gKU.Settings.Theme];
  INTN X;
  INTN Y;
  INTN W;

  X = 244;
  Y = 162;
  W = (INTN)(mWidth - 280) / 2;
  GUICard(X, Y, W * 2 + 8, 82, L"COMMAND ENVIRONMENT", L"70+ commands and aliases / history / quoted arguments", Theme->Accent);
  GUIRegisterButton(X, Y + 102, W * 2 + 8, 46, L"OPEN INTERACTIVE K-UEFI CONSOLE", 80, TRUE);
  GUIRegisterButton(X, Y + 164, W - 8, 38, L"Complete command reference", 81, FALSE);
  GUIRegisterButton(X + W + 8, Y + 164, W - 8, 38, L"Command history", 82, FALSE);
  GUIRegisterButton(X, Y + 212, W - 8, 38, L"Current configuration", 83, FALSE);
  GUIRegisterButton(X + W + 8, Y + 212, W - 8, 38, L"NVRAM variables", 42, FALSE);
  KUGuiDrawText(X, Y + 278, L"Examples", Theme->Accent, gKU.Settings.FontScale);
  KUGuiDrawText(X, Y + 310, L"bootlist     pci     memmap     vol     ls \\EFI", Theme->Text, 1);
  KUGuiDrawText(X, Y + 332, L"theme 3      set safe off     disktest 0 32", Theme->Text, 1);
  KUGuiDrawText(X, Y + 354, L"cat startup.nsh     getvar BootOrder     screenshot", Theme->Text, 1);
}

STATIC VOID
GUIDrawPower (
  VOID
  )
{
  CONST KU_THEME *Theme = &gKUThemes[gKU.Settings.Theme];
  INTN X;
  INTN Y;
  INTN W;

  X = 244;
  Y = 170;
  W = (INTN)(mWidth - 280) / 2;
  GUICard(X, Y, W * 2 + 8, 92, L"POWER CONTROL", L"Every operation asks confirmation unless confirmations are disabled.", Theme->Bad);
  GUIRegisterButton(X, Y + 120, W - 8, 48, L"Cold reboot", 90, FALSE);
  GUIRegisterButton(X + W + 8, Y + 120, W - 8, 48, L"Warm reboot", 91, FALSE);
  GUIRegisterButton(X, Y + 184, W - 8, 48, L"Shut down QEMU", 92, TRUE);
  GUIRegisterButton(X + W + 8, Y + 184, W - 8, 48, L"Exit to OVMF", 93, TRUE);
  KUGuiDrawText(X, Y + 266, L"Settings are saved before reset or shutdown.", Theme->Muted, 1);
}

STATIC VOID
GUIDraw (
  VOID
  )
{
  GUIDrawBase();
  switch (mPage) {
    case 0: GUIDrawOverview(); break;
    case 1: GUIDrawSystem(); break;
    case 2: GUIDrawDevices(); break;
    case 3: GUIDrawBoot(); break;
    case 4: GUIDrawStorage(); break;
    case 5: GUIDrawSecurity(); break;
    case 6: GUIDrawDiagnostics(); break;
    case 7: GUIDrawAppearance(); break;
    case 8: GUIDrawAdvanced(); break;
    case 9: GUIDrawConsole(); break;
    case 10: GUIDrawPower(); break;
  }
  GUICursor();
  GUIPresent();
}

STATIC EFI_STATUS
GUIFirstBootEntry (
  OUT UINT16 *Entry
  )
{
  UINTN Size;
  UINT32 Attributes;
  EFI_STATUS Status;
  Size = sizeof(*Entry);
  Status = gRT->GetVariable(L"BootOrder", &gEfiGlobalVariableGuid, &Attributes, &Size, Entry);
  return Status;
}

STATIC VOID
GUIRunCommand (
  IN CONST CHAR16 *Command
  )
{
  CHAR16 Line[K_UEFI_COMMAND_WIDTH];
  EFI_STATUS Status;

  gKU.TextMode = TRUE;
  gST->ConOut->SetAttribute(gST->ConOut, EFI_TEXT_ATTR(EFI_LIGHTGRAY, EFI_BLACK));
  gST->ConOut->ClearScreen(gST->ConOut);
  Print(L"K-UEFI GUI action: %s\n\n", Command);
  StrCpyS(Line, KU_ARRAY_SIZE(Line), Command);
  Status = KUExecuteCommand(Line);
  Print(L"\nAction result: %r (0x%lx)\n", Status, (UINT64)Status);
  KULog(L"GUI command %s: %r", Command, Status);
  KUPause();
  gKU.TextMode = FALSE;
  KUFlushKeys();
}

STATIC INTN
GUIActivate (
  IN INTN Action
  )
{
  CONST CHAR16 *Command;
  CHAR16 Dynamic[K_UEFI_COMMAND_WIDTH];
  EFI_STATUS Status;
  UINT16 Entry;
  UINTN NextMode;

  Command = NULL;
  if (Action >= 2000 && Action < 2000 + K_UEFI_GUI_PAGES) {
    mPage = (UINTN)(Action - 2000);
    return 0;
  }
  if (Action >= 100 && Action < 100 + K_UEFI_THEME_COUNT) {
    gKU.Settings.Theme = (UINT32)(Action - 100);
    if (gKU.Settings.AutoSave) KUSaveSettings();
    KULog(L"GUI theme %u", gKU.Settings.Theme);
    return 0;
  }
  switch (Action) {
    case 110:
      gKU.Settings.PointerMode = (gKU.Settings.PointerMode + 1) % 3;
      if (gKU.Settings.AutoSave) KUSaveSettings();
      return 0;
    case 111:
      gKU.Settings.ShowGrid = !gKU.Settings.ShowGrid;
      if (gKU.Settings.AutoSave) KUSaveSettings();
      return 0;
    case 112:
      gKU.Settings.HighContrast = !gKU.Settings.HighContrast;
      if (gKU.Settings.AutoSave) KUSaveSettings();
      return 0;
    case 113:
      gKU.Settings.CompactSidebar = !gKU.Settings.CompactSidebar;
      if (gKU.Settings.AutoSave) KUSaveSettings();
      return 0;
    case 114:
      gKU.Settings.AutoSave = !gKU.Settings.AutoSave;
      if (gKU.Settings.AutoSave) KUSaveSettings();
      return 0;
    case 115:
      gKU.Settings.VerboseLog = !gKU.Settings.VerboseLog;
      if (gKU.Settings.AutoSave) KUSaveSettings();
      return 0;
    case 120: Command = L"run \\EFI\\AuroraOS\\AuroraOS.efi"; break;
    case 121: Command = L"bootadd \"AuroraOS\" \\EFI\\AuroraOS\\AuroraOS.efi"; break;
    case 18:
      NextMode = (gKU.Gop->Mode->Mode + 1) % gKU.Gop->Mode->MaxMode;
      Status = KUSetGopMode(NextMode);
      if (!EFI_ERROR(Status)) GUIAllocate();
      return 0;
    case 21:
      if (!EFI_ERROR(GUIFirstBootEntry(&Entry))) {
        UnicodeSPrint(Dynamic, sizeof(Dynamic), L"bootnext %04X", Entry);
        Command = Dynamic;
      }
      break;
    case 23: Command = L"bootadd \"K-UEFI\" \\EFI\\BOOT\\BOOTX64.EFI"; break;
    case 25:
      if (!EFI_ERROR(GUIFirstBootEntry(&Entry))) {
        UnicodeSPrint(Dynamic, sizeof(Dynamic), L"bootlaunch %04X", Entry);
        Command = Dynamic;
      }
      break;
    case 26: Command = L"run \\EFI\\BOOT\\BOOTX64.EFI"; break;
    case 44:
      gKU.Settings.SafeMode = !gKU.Settings.SafeMode;
      if (gKU.Settings.AutoSave) KUSaveSettings();
      return 0;
    case 45:
      gKU.Settings.ConfirmWrites = !gKU.Settings.ConfirmWrites;
      if (gKU.Settings.AutoSave) KUSaveSettings();
      return 0;
    case 62:
      if (gKU.Settings.MouseSpeed > 1) gKU.Settings.MouseSpeed--;
      if (gKU.Settings.AutoSave) KUSaveSettings();
      return 0;
    case 63:
      if (gKU.Settings.MouseSpeed < 8) gKU.Settings.MouseSpeed++;
      if (gKU.Settings.AutoSave) KUSaveSettings();
      return 0;
    case 64:
      gKU.Settings.FontScale = gKU.Settings.FontScale % 3 + 1;
      if (gKU.Settings.AutoSave) KUSaveSettings();
      return 0;
    case 65:
      gKU.Settings.CursorStyle = (gKU.Settings.CursorStyle + 1) % 4;
      if (gKU.Settings.AutoSave) KUSaveSettings();
      return 0;
    case 66:
      gKU.Settings.ShowScanlines = !gKU.Settings.ShowScanlines;
      if (gKU.Settings.AutoSave) KUSaveSettings();
      return 0;
    case 67:
      gKU.Settings.Animations = !gKU.Settings.Animations;
      if (gKU.Settings.AutoSave) KUSaveSettings();
      return 0;
    case 68:
      gKU.Settings.DefaultMode = KuModeTui;
      if (gKU.Settings.AutoSave) KUSaveSettings();
      return 0;
    case 69:
      gKU.Settings.DefaultMode = KuModeGui;
      if (gKU.Settings.AutoSave) KUSaveSettings();
      return 0;
    case 70:
      KUSaveSettings();
      return 0;
    case 71: Command = L"resetcfg"; break;
    case 80:
      gKU.TextMode = TRUE;
      KUConsole();
      gKU.TextMode = FALSE;
      if (!gKU.Running) return GUI_ACTION_EXIT;
      KUFlushKeys();
      return 0;
    case 93:
      gKU.Running = FALSE;
      return GUI_ACTION_EXIT;
    case 1: Command = L"status"; break;
    case 2: Command = L"firmware"; break;
    case 3: Command = L"cpu"; break;
    case 4: Command = L"mem"; break;
    case 5: Command = L"memmap"; break;
    case 6: Command = L"tables"; break;
    case 7: Command = L"time"; break;
    case 9: Command = L"tpm"; break;
    case 10: Command = L"pci"; break;
    case 11: Command = L"blk"; break;
    case 12: Command = L"net"; break;
    case 13: Command = L"usb"; break;
    case 14: Command = L"gop"; break;
    case 15: Command = L"input"; break;
    case 16: Command = L"devices"; break;
    case 20: Command = L"bootlist"; break;
    case 22: Command = L"bootclear"; break;
    case 30: Command = L"vol"; break;
    case 31: Command = L"ls"; break;
    case 32: Command = L"screenshot"; break;
    case 33: Command = L"savelog"; break;
    case 40: Command = L"secure"; break;
    case 41: Command = L"tpm"; break;
    case 42: Command = L"vars"; break;
    case 43: Command = L"settings"; break;
    case 46: Command = L"log"; break;
    case 50: Command = L"diag"; break;
    case 51: Command = L"memtest"; break;
    case 52: Command = L"disktest 0 32"; break;
    case 53: Command = L"pci"; break;
    case 54: Command = L"gop"; break;
    case 81: Command = L"help all"; break;
    case 82: Command = L"history"; break;
    case 83: Command = L"settings"; break;
    case 90: Command = L"reboot"; break;
    case 91: Command = L"warmreset"; break;
    case 92: Command = L"shutdown"; break;
    default: return 0;
  }
  if (Command != NULL) GUIRunCommand(Command);
  return 0;
}

STATIC VOID
GUISplash (
  VOID
  )
{
  CONST KU_THEME *Theme = &gKUThemes[gKU.Settings.Theme];
  UINTN Frame;
  UINTN BarWidth;

  if (!gKU.Settings.Animations) return;
  BarWidth = mWidth > 600 ? 420 : mWidth - 80;
  for (Frame = 0; Frame <= 16; Frame++) {
    GUIRect(0, 0, mWidth, mHeight, Theme->Background);
    GUIRect(mWidth / 2 - 48, mHeight / 2 - 110, 96, 96, Theme->Accent);
    KUGuiDrawText(mWidth / 2 - 24, mHeight / 2 - 94, L"K", Theme->Background, 4);
    GUITextCentered(0, mHeight / 2 + 14, mWidth, L"K-UEFI", Theme->Text, 3);
    GUITextCentered(0, mHeight / 2 + 52, mWidth, L"AURORA / QEMU OVMF", Theme->Muted, 1);
    GUIRect(mWidth / 2 - BarWidth / 2, mHeight / 2 + 86, BarWidth, 8, Theme->PanelAlt);
    GUIRect(mWidth / 2 - BarWidth / 2, mHeight / 2 + 86, BarWidth * Frame / 16, 8, Theme->Accent2);
    GUIPresent();
    gBS->Stall(24000);
  }
}

/**
  Select a physical pointer interface rather than an empty ConSplitter
  virtual endpoint.  OVMF publishes the latter even when no mouse exists.
**/
STATIC
EFI_STATUS
GUIFindPhysicalPointer (
  IN  EFI_GUID  *Protocol,
  OUT VOID      **Interface
  )
{
  EFI_STATUS                Status;
  EFI_HANDLE                *Handles;
  UINTN                     HandleCount;
  UINTN                     Index;
  EFI_DEVICE_PATH_PROTOCOL  *DevicePath;

  Handles = NULL;
  *Interface = NULL;
  Status = gBS->LocateHandleBuffer (
                  ByProtocol,
                  Protocol,
                  NULL,
                  &HandleCount,
                  &Handles
                  );
  if (EFI_ERROR (Status)) {
    return Status;
  }
  for (Index = 0; Index < HandleCount; ++Index) {
    DevicePath = NULL;
    if (EFI_ERROR (gBS->HandleProtocol (
                         Handles[Index],
                         &gEfiDevicePathProtocolGuid,
                         (VOID **)&DevicePath
                         ))) {
      continue;
    }
    Status = gBS->HandleProtocol (Handles[Index], Protocol, Interface);
    if (!EFI_ERROR (Status) && (*Interface != NULL)) {
      FreePool (Handles);
      return EFI_SUCCESS;
    }
  }
  FreePool (Handles);
  return EFI_NOT_FOUND;
}

STATIC BOOLEAN
GUIPollPointer (
  VOID
  )
{
  EFI_STATUS Status;
  EFI_SIMPLE_POINTER_STATE State;
  EFI_ABSOLUTE_POINTER_STATE AbsState;
  INTN NewX;
  INTN NewY;
  UINT64 Range;
  BOOLEAN LeftDown;
  BOOLEAN AbsoluteUpdated;

  LeftDown = mLeftWasDown;
  AbsoluteUpdated = FALSE;
  if (gKU.Settings.PointerMode != 2 && gKU.AbsPointer != NULL) {
    Status = gKU.AbsPointer->GetState(gKU.AbsPointer, &AbsState);
    if (!EFI_ERROR(Status)) {
      Range = gKU.AbsPointer->Mode->AbsoluteMaxX - gKU.AbsPointer->Mode->AbsoluteMinX;
      if (Range != 0) gKU.MouseX = (UINTN)((AbsState.CurrentX - gKU.AbsPointer->Mode->AbsoluteMinX) * mWidth / (Range + 1));
      Range = gKU.AbsPointer->Mode->AbsoluteMaxY - gKU.AbsPointer->Mode->AbsoluteMinY;
      if (Range != 0) gKU.MouseY = (UINTN)((AbsState.CurrentY - gKU.AbsPointer->Mode->AbsoluteMinY) * mHeight / (Range + 1));
      if (gKU.MouseX >= mWidth) gKU.MouseX = mWidth - 1;
      if (gKU.MouseY >= mHeight) gKU.MouseY = mHeight - 1;
      LeftDown = (AbsState.ActiveButtons & 1) != 0;
      AbsoluteUpdated = TRUE;
    }
  }
  if (!AbsoluteUpdated && gKU.Settings.PointerMode != 1 && gKU.Pointer != NULL) {
    Status = gKU.Pointer->GetState(gKU.Pointer, &State);
    if (!EFI_ERROR(Status)) {
      NewX = (INTN)gKU.MouseX + State.RelativeMovementX * (INTN)gKU.Settings.MouseSpeed / 4;
      NewY = (INTN)gKU.MouseY + State.RelativeMovementY * (INTN)gKU.Settings.MouseSpeed / 4;
      if (NewX < 0) NewX = 0;
      if (NewY < 0) NewY = 0;
      if ((UINTN)NewX >= mWidth) NewX = (INTN)mWidth - 1;
      if ((UINTN)NewY >= mHeight) NewY = (INTN)mHeight - 1;
      gKU.MouseX = (UINTN)NewX;
      gKU.MouseY = (UINTN)NewY;
      LeftDown = State.LeftButton;
    }
  }
  return LeftDown;
}

EFI_STATUS
KUGui (
  VOID
  )
{
  EFI_STATUS Status;
  EFI_EVENT Events[4];
  UINTN EventCount;
  UINTN Index;
  EFI_INPUT_KEY Key;
  BOOLEAN LeftDown;
  BOOLEAN Clicked;
  UINTN Button;
  INTN Result;

  /* Controller connections are performed once by KUInitialize. Reconnecting
     every handle here can tear down active console, pointer and storage
     stacks on each F2 transition and can hang firmware implementations. */
  Status = gBS->LocateProtocol(&gEfiGraphicsOutputProtocolGuid, NULL, (VOID **)&gKU.Gop);
  if (EFI_ERROR(Status) || gKU.Gop == NULL) return EFI_UNSUPPORTED;
  Status = GUISetBestMode();
  if (EFI_ERROR(Status)) return Status;
  Status = GUIAllocate();
  if (EFI_ERROR(Status)) return Status;
  GUIFindPhysicalPointer(&gEfiSimplePointerProtocolGuid, (VOID **)&gKU.Pointer);
  GUIFindPhysicalPointer(&gEfiAbsolutePointerProtocolGuid, (VOID **)&gKU.AbsPointer);
  if (EFI_ERROR(gBS->CreateEvent(EVT_TIMER, TPL_CALLBACK, NULL, NULL, &mGuiTimer))) {
    FreePool(mCanvas);
    mCanvas = NULL;
    return EFI_OUT_OF_RESOURCES;
  }
  gBS->SetTimer(mGuiTimer, TimerPeriodic, 1000000);
  mPage = 0;
  mLeftWasDown = FALSE;
  gKU.TextMode = FALSE;
  KUFlushKeys();
  GUISplash();
  GUIDraw();

  for (;;) {
    EventCount = 0;
    Events[EventCount++] = gST->ConIn->WaitForKey;
    if (gKU.Pointer != NULL) Events[EventCount++] = gKU.Pointer->WaitForInput;
    if (gKU.AbsPointer != NULL) Events[EventCount++] = gKU.AbsPointer->WaitForInput;
    Events[EventCount++] = mGuiTimer;
    Status = gBS->WaitForEvent(EventCount, Events, &Index);
    if (EFI_ERROR(Status)) continue;
    Result = 0;

    LeftDown = GUIPollPointer();
    Clicked = LeftDown && !mLeftWasDown;
    mLeftWasDown = LeftDown;
    if (Clicked) {
      for (Button = mButtonCount; Button > 0; Button--) {
        if (GUIInRect(gKU.MouseX, gKU.MouseY, mButtons[Button - 1].X, mButtons[Button - 1].Y, mButtons[Button - 1].W, mButtons[Button - 1].H)) {
          Result = GUIActivate(mButtons[Button - 1].Action);
          break;
        }
      }
    }
    if (Index == 0) {
      gST->ConIn->ReadKeyStroke(gST->ConIn, &Key);
      if (Key.ScanCode == SCAN_F1 || Key.ScanCode == SCAN_ESC) {
        Status = EFI_ABORTED;
        break;
      }
      if (Key.ScanCode == SCAN_F10) {
        gKU.Running = FALSE;
        Status = EFI_SUCCESS;
        break;
      }
      if (Key.ScanCode == SCAN_F8) {
        Result = GUIActivate(80);
      } else if (Key.ScanCode == SCAN_LEFT || Key.ScanCode == SCAN_UP || Key.ScanCode == SCAN_PAGE_UP) {
        mPage = mPage == 0 ? K_UEFI_GUI_PAGES - 1 : mPage - 1;
      } else if (Key.ScanCode == SCAN_RIGHT || Key.ScanCode == SCAN_DOWN || Key.ScanCode == SCAN_PAGE_DOWN) {
        mPage = (mPage + 1) % K_UEFI_GUI_PAGES;
      } else if (Key.UnicodeChar >= L'0' && Key.UnicodeChar <= L'9') {
        mPage = (UINTN)(Key.UnicodeChar - L'0');
      }
    }
    if (Result == GUI_ACTION_EXIT || !gKU.Running) {
      Status = EFI_SUCCESS;
      break;
    }
    GUIDraw();
  }
  gBS->SetTimer(mGuiTimer, TimerCancel, 0);
  gBS->CloseEvent(mGuiTimer);
  mGuiTimer = NULL;
  if (mCanvas != NULL) { FreePool(mCanvas); mCanvas = NULL; }
  gKU.TextMode = TRUE;
  KUFlushKeys();
  return Status;
}

#include <KUefi.h>

CHAR16 gKULog[K_UEFI_LOG_LINES][K_UEFI_LOG_WIDTH];
UINTN gKULogCount;

CONST KU_THEME gKUThemes[K_UEFI_THEME_COUNT] = {
  { KU_RGB(7,10,20),    KU_RGB(15,22,38),   KU_RGB(23,33,54),   KU_RGB(229,237,255), KU_RGB(132,150,180), KU_RGB(0,229,255),  KU_RGB(171,71,255),  KU_RGB(50,230,160),  KU_RGB(255,190,70), KU_RGB(255,85,110), KU_RGB(39,62,89),   L"Neon Forge" },
  { KU_RGB(3,12,13),    KU_RGB(7,25,25),    KU_RGB(12,39,37),   KU_RGB(215,255,242), KU_RGB(117,173,159), KU_RGB(45,255,180), KU_RGB(0,188,212),  KU_RGB(90,240,150),  KU_RGB(255,210,80), KU_RGB(255,95,95),  KU_RGB(25,73,65),   L"Matrix Mint" },
  { KU_RGB(18,10,4),    KU_RGB(31,20,9),    KU_RGB(48,31,12),   KU_RGB(255,239,199), KU_RGB(189,151,99),  KU_RGB(255,174,45), KU_RGB(255,99,48),  KU_RGB(113,224,133), KU_RGB(255,205,66), KU_RGB(255,83,73),  KU_RGB(90,54,20),   L"Amber Core" },
  { KU_RGB(10,8,22),    KU_RGB(21,16,40),   KU_RGB(34,24,59),   KU_RGB(241,230,255), KU_RGB(166,145,192), KU_RGB(196,126,255),KU_RGB(255,102,196),KU_RGB(88,231,181),  KU_RGB(255,205,95), KU_RGB(255,96,135), KU_RGB(62,43,89),   L"Ultraviolet" },
  { KU_RGB(225,232,240),KU_RGB(243,246,250),KU_RGB(255,255,255),KU_RGB(23,35,52),    KU_RGB(88,105,127),  KU_RGB(0,111,190),  KU_RGB(112,62,180), KU_RGB(0,135,90),    KU_RGB(178,107,0),  KU_RGB(190,40,55),  KU_RGB(182,196,212),L"Glacier Light" },
  { KU_RGB(0,0,0),      KU_RGB(5,5,5),      KU_RGB(15,15,15),   KU_RGB(235,235,235), KU_RGB(135,135,135), KU_RGB(255,255,255),KU_RGB(180,180,180),KU_RGB(210,210,210), KU_RGB(190,190,190),KU_RGB(255,90,90),  KU_RGB(70,70,70),   L"Monochrome" }
};

EFI_STATUS
KUInitialize (
  IN EFI_HANDLE ImageHandle
  )
{
  EFI_STATUS Status;
  EFI_LOADED_IMAGE_PROTOCOL *LoadedImage;
  EFI_DEVICE_PATH_PROTOCOL *DriverPath;
  EFI_HANDLE DriverImage;
  EFI_HANDLE *Handles;
  UINTN HandleCount;
  UINTN Index;

  ZeroMem(&gKU, sizeof(gKU));
  gKU.ImageHandle = ImageHandle;
  gKU.TextMode = TRUE;
  gKU.MouseX = 100;
  gKU.MouseY = 100;
  gKU.FsIndex = 0;
  StrCpyS(gKU.Cwd, K_UEFI_MAX_PATH, L"\\");
  KULoadDefaults();

  LoadedImage = NULL;
  if (!EFI_ERROR(gBS->HandleProtocol(
                   ImageHandle,
                   &gEfiLoadedImageProtocolGuid,
                   (VOID **)&LoadedImage)) && LoadedImage->DeviceHandle != NULL) {
    DriverPath = FileDevicePath(
                   LoadedImage->DeviceHandle,
                   L"\\EFI\\K-UEFI\\VirtioInputDxe.efi");
    if (DriverPath != NULL) {
      DriverImage = NULL;
      Status = gBS->LoadImage(FALSE, ImageHandle, DriverPath, NULL, 0, &DriverImage);
      if (!EFI_ERROR(Status)) {
        Status = gBS->StartImage(DriverImage, NULL, NULL);
        if (EFI_ERROR(Status)) {
          gBS->UnloadImage(DriverImage);
        } else {
          /* Bind the newly loaded input driver once, before either UI starts.
             KUGui must not recursively reconnect every firmware handle. */
          Handles = NULL;
          if (!EFI_ERROR(gBS->LocateHandleBuffer(AllHandles, NULL, NULL, &HandleCount, &Handles))) {
            for (Index = 0; Index < HandleCount; Index++) {
              gBS->ConnectController(Handles[Index], NULL, NULL, TRUE);
            }
            FreePool(Handles);
          }
        }
      }
      FreePool(DriverPath);
    }
  }

  gBS->LocateProtocol(&gEfiGraphicsOutputProtocolGuid, NULL, (VOID **)&gKU.Gop);
  Status = gBS->LocateProtocol(&gEfiSimplePointerProtocolGuid, NULL, (VOID **)&gKU.Pointer);
  if (EFI_ERROR(Status)) {
    gKU.Pointer = NULL;
  }
  Status = gBS->LocateProtocol(&gEfiAbsolutePointerProtocolGuid, NULL, (VOID **)&gKU.AbsPointer);
  if (EFI_ERROR(Status)) {
    gKU.AbsPointer = NULL;
  }
  gKU.StartTicks = GetPerformanceCounter();
  return EFI_SUCCESS;
}

VOID
KULoadDefaults (
  VOID
  )
{
  ZeroMem(&gKU.Settings, sizeof(gKU.Settings));
  gKU.Settings.Signature = K_UEFI_SETTINGS_SIG;
  gKU.Settings.Version = K_UEFI_SETTINGS_VERSION;
  gKU.Settings.DefaultMode = KuModeTui;
  gKU.Settings.Theme = 0;
  gKU.Settings.MouseSpeed = 4;
  gKU.Settings.FontScale = 2;
  gKU.Settings.CursorStyle = 0;
  gKU.Settings.SafeMode = 1;
  gKU.Settings.ConfirmWrites = 1;
  gKU.Settings.ShowScanlines = 0;
  gKU.Settings.Animations = 1;
  gKU.Settings.AutoSave = 1;
  gKU.Settings.ShowGrid = 0;
  gKU.Settings.PointerMode = 0;
  gKU.Settings.HighContrast = 0;
  gKU.Settings.CompactSidebar = 0;
}

EFI_STATUS
KULoadSettings (
  VOID
  )
{
  KU_SETTINGS Settings;
  UINTN Size;
  UINT32 Attributes;
  EFI_STATUS Status;

  Size = sizeof(Settings);
  ZeroMem(&Settings, sizeof(Settings));
  Status = gRT->GetVariable(K_UEFI_VARIABLE, &gKUefiVendorGuid, &Attributes, &Size, &Settings);
  if (EFI_ERROR(Status)) {
    KULoadDefaults();
    return Status;
  }
  if (Settings.Signature != K_UEFI_SETTINGS_SIG || Settings.Version != K_UEFI_SETTINGS_VERSION || Size != sizeof(Settings)) {
    KULoadDefaults();
    return EFI_COMPROMISED_DATA;
  }
  if (Settings.Theme >= K_UEFI_THEME_COUNT || Settings.FontScale < 1 || Settings.FontScale > 3 || Settings.MouseSpeed < 1 || Settings.MouseSpeed > 8 || Settings.PointerMode > 2) {
    KULoadDefaults();
    return EFI_COMPROMISED_DATA;
  }
  CopyMem(&gKU.Settings, &Settings, sizeof(Settings));
  return EFI_SUCCESS;
}

EFI_STATUS
KUSaveSettings (
  VOID
  )
{
  gKU.Settings.Signature = K_UEFI_SETTINGS_SIG;
  gKU.Settings.Version = K_UEFI_SETTINGS_VERSION;
  return gRT->SetVariable(
                K_UEFI_VARIABLE,
                &gKUefiVendorGuid,
                EFI_VARIABLE_NON_VOLATILE | EFI_VARIABLE_BOOTSERVICE_ACCESS | EFI_VARIABLE_RUNTIME_ACCESS,
                sizeof(gKU.Settings),
                &gKU.Settings
                );
}

VOID
EFIAPI
KULog (
  IN CONST CHAR16 *Format,
  ...
  )
{
  VA_LIST Args;
  CHAR16 Line[K_UEFI_LOG_WIDTH];
  EFI_TIME Time;

  VA_START(Args, Format);
  UnicodeVSPrint(Line, sizeof(Line), Format, Args);
  VA_END(Args);
  if (gKULogCount == K_UEFI_LOG_LINES) {
    CopyMem(&gKULog[0], &gKULog[1], (K_UEFI_LOG_LINES - 1) * sizeof(gKULog[0]));
    gKULogCount--;
  }
  if (!EFI_ERROR(gRT->GetTime(&Time, NULL))) {
    UnicodeSPrint(gKULog[gKULogCount], sizeof(gKULog[0]), L"%02u:%02u:%02u %s", Time.Hour, Time.Minute, Time.Second, Line);
  } else {
    StrCpyS(gKULog[gKULogCount], K_UEFI_LOG_WIDTH, Line);
  }
  gKULogCount++;
  if (gKU.Settings.VerboseLog) {
    DEBUG((DEBUG_INFO, "%s\n", Line));
  }
}

VOID
KUShowLog (
  VOID
  )
{
  UINTN Index;
  KUHeader(L"SESSION LOG", L"Newest entries are shown last");
  for (Index = 0; Index < gKULogCount; Index++) {
    Print(L"%3u  %s\n", Index + 1, gKULog[Index]);
  }
  if (gKULogCount == 0) {
    Print(L"The log is empty.\n");
  }
}

EFI_STATUS
KUSaveLog (
  VOID
  )
{
  EFI_STATUS Status;
  UINTN Index;

  Status = KUMakeDirectory(L"\\EFI\\K-UEFI");
  if (EFI_ERROR(Status) && Status != EFI_ALREADY_STARTED) {
    return Status;
  }
  Status = KUWriteTextFile(L"\\EFI\\K-UEFI\\K-UEFI.log", L"K-UEFI session log\r\n", FALSE);
  if (EFI_ERROR(Status)) {
    return Status;
  }
  for (Index = 0; Index < gKULogCount; Index++) {
    Status = KUWriteTextFile(L"\\EFI\\K-UEFI\\K-UEFI.log", gKULog[Index], TRUE);
    if (!EFI_ERROR(Status)) {
      Status = KUWriteTextFile(L"\\EFI\\K-UEFI\\K-UEFI.log", L"\r\n", TRUE);
    }
    if (EFI_ERROR(Status)) {
      break;
    }
  }
  KULog(L"Log saved: %r", Status);
  return Status;
}

STATIC CHAR16
KUUpper (
  IN CHAR16 C
  )
{
  return (C >= L'a' && C <= L'z') ? (CHAR16)(C - L'a' + L'A') : C;
}

INTN
KUStriCmp (
  IN CONST CHAR16 *A,
  IN CONST CHAR16 *B
  )
{
  while (*A != L'\0' && *B != L'\0') {
    if (KUUpper(*A) != KUUpper(*B)) {
      return (INTN)KUUpper(*A) - (INTN)KUUpper(*B);
    }
    A++;
    B++;
  }
  return (INTN)KUUpper(*A) - (INTN)KUUpper(*B);
}

INTN
KUStrniCmp (
  IN CONST CHAR16 *A,
  IN CONST CHAR16 *B,
  IN UINTN Length
  )
{
  UINTN Index;
  for (Index = 0; Index < Length; Index++) {
    if (KUUpper(A[Index]) != KUUpper(B[Index])) {
      return (INTN)KUUpper(A[Index]) - (INTN)KUUpper(B[Index]);
    }
    if (A[Index] == L'\0' || B[Index] == L'\0') {
      break;
    }
  }
  return 0;
}

BOOLEAN
KUStrContains (
  IN CONST CHAR16 *Text,
  IN CONST CHAR16 *Needle
  )
{
  UINTN Length;
  UINTN Index;
  if (Text == NULL || Needle == NULL || *Needle == L'\0') {
    return TRUE;
  }
  Length = StrLen(Needle);
  for (Index = 0; Index + Length <= StrLen(Text); Index++) {
    if (KUStrniCmp(Text + Index, Needle, Length) == 0) {
      return TRUE;
    }
  }
  return FALSE;
}

CHAR16 *
KUSkipSpaces (
  IN CHAR16 *Text
  )
{
  while (*Text == L' ' || *Text == L'\t' || *Text == L'\r' || *Text == L'\n') {
    Text++;
  }
  return Text;
}

VOID
KUTrim (
  IN OUT CHAR16 *Text
  )
{
  UINTN Length;
  CHAR16 *Start;
  Start = KUSkipSpaces(Text);
  if (Start != Text) {
    CopyMem(Text, Start, (StrLen(Start) + 1) * sizeof(CHAR16));
  }
  Length = StrLen(Text);
  while (Length > 0 && (Text[Length - 1] == L' ' || Text[Length - 1] == L'\t' || Text[Length - 1] == L'\r' || Text[Length - 1] == L'\n')) {
    Text[--Length] = L'\0';
  }
}

UINT64
KUParseNumber (
  IN CONST CHAR16 *Text,
  OUT EFI_STATUS *Status
  )
{
  UINT64 Value;
  Value = 0;
  if (Text == NULL || *Text == L'\0') {
    *Status = EFI_INVALID_PARAMETER;
    return 0;
  }
  if (Text[0] == L'0' && (Text[1] == L'x' || Text[1] == L'X')) {
    *Status = StrHexToUint64S(Text + 2, NULL, &Value);
  } else {
    *Status = StrDecimalToUint64S(Text, NULL, &Value);
  }
  return Value;
}

CONST CHAR16 *
KUBoolean (
  IN UINTN Value
  )
{
  return Value ? L"ON" : L"OFF";
}

EFI_INPUT_KEY
KUGetKey (
  VOID
  )
{
  EFI_INPUT_KEY Key;
  UINTN Index;
  ZeroMem(&Key, sizeof(Key));
  gBS->WaitForEvent(1, &gST->ConIn->WaitForKey, &Index);
  gST->ConIn->ReadKeyStroke(gST->ConIn, &Key);
  return Key;
}

VOID
KUFlushKeys (
  VOID
  )
{
  EFI_INPUT_KEY Key;
  /* Drain pending input without resetting the console/input driver stack. */
  while (!EFI_ERROR(gST->ConIn->ReadKeyStroke(gST->ConIn, &Key))) {
  }
}

VOID
KUPause (
  VOID
  )
{
  Print(L"\nPress any key to continue...");
  KUFlushKeys();
  KUGetKey();
  Print(L"\n");
}

EFI_STATUS
KUConfirm (
  IN CONST CHAR16 *Prompt
  )
{
  EFI_INPUT_KEY Key;
  if (!gKU.Settings.ConfirmWrites) {
    return EFI_SUCCESS;
  }
  Print(L"\n%s\nPress Y to confirm, any other key to cancel.\n", Prompt);
  KUFlushKeys();
  Key = KUGetKey();
  if (Key.UnicodeChar == L'y' || Key.UnicodeChar == L'Y') {
    return EFI_SUCCESS;
  }
  return EFI_ABORTED;
}

VOID
KUStatusLine (
  IN EFI_STATUS Status
  )
{
  Print(L"Result: %r (0x%lx)\n", Status, (UINT64)Status);
}

VOID
KUHeader (
  IN CONST CHAR16 *Title,
  IN CONST CHAR16 *Subtitle
  )
{
  UINTN Columns;
  UINTN Rows;
  Columns = 80;
  Rows = 25;
  gST->ConOut->QueryMode(gST->ConOut, gST->ConOut->Mode->Mode, &Columns, &Rows);
  gST->ConOut->ClearScreen(gST->ConOut);
  gST->ConOut->SetAttribute(gST->ConOut, EFI_TEXT_ATTR(EFI_BLACK, EFI_LIGHTCYAN));
  Print(L" K-UEFI %s | %-.*s", K_UEFI_VERSION, (INTN)(Columns > 35 ? Columns - 35 : 20), Title);
  gST->ConOut->SetAttribute(gST->ConOut, EFI_TEXT_ATTR(EFI_LIGHTGRAY, EFI_BLACK));
  Print(L"\n %s\n\n", Subtitle == NULL ? L"QEMU / OVMF firmware workbench" : Subtitle);
}

VOID
KUFormatSize (
  IN UINT64 Bytes,
  OUT CHAR16 *Out,
  IN UINTN OutSize
  )
{
  CONST CHAR16 *Units[] = { L"B", L"KiB", L"MiB", L"GiB", L"TiB" };
  UINTN Unit;
  UINT64 Whole;
  UINT64 Fraction;
  Unit = 0;
  Whole = Bytes;
  while (Whole >= 1024 && Unit < 4) {
    Whole = Whole / 1024;
    Unit++;
  }
  if (Unit == 0) {
    UnicodeSPrint(Out, OutSize, L"%lu B", Bytes);
    return;
  }
  Whole = Bytes >> (Unit * 10);
  Fraction = ((Bytes - (Whole << (Unit * 10))) * 10) >> (Unit * 10);
  UnicodeSPrint(Out, OutSize, L"%lu.%lu %s", Whole, Fraction, Units[Unit]);
}

UINT64
KUMemoryTotal (
  VOID
  )
{
  EFI_MEMORY_DESCRIPTOR *Map;
  EFI_MEMORY_DESCRIPTOR *Entry;
  UINTN MapSize;
  UINTN MapKey;
  UINTN DescriptorSize;
  UINT32 DescriptorVersion;
  UINTN Count;
  UINTN Index;
  UINT64 Total;
  EFI_STATUS Status;

  MapSize = 0;
  Map = NULL;
  Total = 0;
  Status = gBS->GetMemoryMap(&MapSize, Map, &MapKey, &DescriptorSize, &DescriptorVersion);
  if (Status != EFI_BUFFER_TOO_SMALL) {
    return 0;
  }
  MapSize += DescriptorSize * 8;
  Map = AllocatePool(MapSize);
  if (Map == NULL) {
    return 0;
  }
  Status = gBS->GetMemoryMap(&MapSize, Map, &MapKey, &DescriptorSize, &DescriptorVersion);
  if (!EFI_ERROR(Status)) {
    Count = MapSize / DescriptorSize;
    for (Index = 0; Index < Count; Index++) {
      Entry = (EFI_MEMORY_DESCRIPTOR *)((UINT8 *)Map + Index * DescriptorSize);
      Total += MultU64x32(Entry->NumberOfPages, EFI_PAGE_SIZE);
    }
  }
  FreePool(Map);
  return Total;
}

UINTN
KUProtocolCount (
  IN EFI_GUID *Protocol
  )
{
  EFI_HANDLE *Handles;
  UINTN Count;
  Count = 0;
  if (!EFI_ERROR(gBS->LocateHandleBuffer(ByProtocol, Protocol, NULL, &Count, &Handles))) {
    FreePool(Handles);
  }
  return Count;
}

EFI_STATUS
KUGetFsHandle (
  IN UINTN Index,
  OUT EFI_HANDLE *Handle
  )
{
  EFI_STATUS Status;
  EFI_HANDLE *Handles;
  UINTN Count;

  Handles = NULL;
  Count = 0;
  Status = gBS->LocateHandleBuffer(ByProtocol, &gEfiSimpleFileSystemProtocolGuid, NULL, &Count, &Handles);
  if (EFI_ERROR(Status)) {
    return Status;
  }
  if (Index >= Count) {
    FreePool(Handles);
    return EFI_NOT_FOUND;
  }
  *Handle = Handles[Index];
  FreePool(Handles);
  return EFI_SUCCESS;
}

EFI_STATUS
KUOpenRoot (
  IN UINTN Index,
  OUT EFI_FILE_PROTOCOL **Root
  )
{
  EFI_STATUS Status;
  EFI_HANDLE Handle;
  EFI_SIMPLE_FILE_SYSTEM_PROTOCOL *Fs;

  Status = KUGetFsHandle(Index, &Handle);
  if (EFI_ERROR(Status)) {
    return Status;
  }
  Status = gBS->HandleProtocol(Handle, &gEfiSimpleFileSystemProtocolGuid, (VOID **)&Fs);
  if (EFI_ERROR(Status)) {
    return Status;
  }
  return Fs->OpenVolume(Fs, Root);
}

STATIC VOID
KUNormalizePath (
  IN OUT CHAR16 *Path
  )
{
  UINTN Read;
  UINTN Write;
  UINTN Starts[K_UEFI_MAX_PATH / 2];
  UINTN Depth;
  UINTN Length;

  Length = StrLen(Path);
  for (Read = 0; Read < Length; Read++) {
    if (Path[Read] == L'/') {
      Path[Read] = L'\\';
    }
  }
  Read = 0;
  Write = 1;
  Depth = 0;
  Path[0] = L'\\';
  while (Read < Length) {
    while (Path[Read] == L'\\' || Path[Read] == L'/') {
      Read++;
    }
    if (Path[Read] == L'\0' || Read >= Length) {
      break;
    }
    if (Path[Read] == L'.' && (Path[Read + 1] == L'\\' || Path[Read + 1] == L'/' || Path[Read + 1] == L'\0')) {
      Read++;
      continue;
    }
    if (Path[Read] == L'.' && Path[Read + 1] == L'.' && (Path[Read + 2] == L'\\' || Path[Read + 2] == L'/' || Path[Read + 2] == L'\0')) {
      Read += 2;
      if (Depth > 0) {
        Depth--;
        Write = Starts[Depth];
      }
      continue;
    }
    Starts[Depth++] = Write;
    if (Write > 1) {
      Path[Write++] = L'\\';
    }
    while (Read < Length && Path[Read] != L'\\' && Path[Read] != L'/' && Path[Read] != L'\0') {
      Path[Write++] = Path[Read++];
    }
  }
  if (Write > 1 && Path[Write - 1] == L'\\') {
    Write--;
  }
  Path[Write] = L'\0';
}

EFI_STATUS
KUResolvePath (
  IN CONST CHAR16 *Input,
  OUT CHAR16 *Output,
  IN UINTN OutputSize
  )
{
  CHAR16 Combined[K_UEFI_MAX_PATH * 2];
  CONST CHAR16 *Path;
  EFI_STATUS Status;
  UINT64 Index;

  if (Input == NULL || Output == NULL || OutputSize < 4) {
    return EFI_INVALID_PARAMETER;
  }
  Path = Input;
  if ((Path[0] == L'f' || Path[0] == L'F') && (Path[1] == L's' || Path[1] == L'S')) {
    Index = KUParseNumber(Path + 2, &Status);
    if (!EFI_ERROR(Status)) {
      CONST CHAR16 *Colon = Path + 2;
      while (*Colon != L'\0' && *Colon != L':') {
        Colon++;
      }
      if (*Colon == L':') {
        gKU.FsIndex = (UINTN)Index;
        Path = Colon + 1;
      }
    }
  } else if (Path[0] >= L'0' && Path[0] <= L'9') {
    CONST CHAR16 *Colon = Path;
    while (*Colon >= L'0' && *Colon <= L'9') {
      Colon++;
    }
    if (*Colon == L':') {
      Index = KUParseNumber(Path, &Status);
      if (!EFI_ERROR(Status)) {
        gKU.FsIndex = (UINTN)Index;
        Path = Colon + 1;
      }
    }
  }

  if (*Path == L'\\' || *Path == L'/' || *Path == L'\0') {
    StrCpyS(Combined, KU_ARRAY_SIZE(Combined), (*Path == L'\0') ? L"\\" : Path);
  } else {
    UnicodeSPrint(Combined, sizeof(Combined), L"%s%s%s", gKU.Cwd, (StrLen(gKU.Cwd) > 1) ? L"\\" : L"", Path);
  }
  KUNormalizePath(Combined);
  return StrCpyS(Output, OutputSize, Combined);
}

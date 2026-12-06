#include <KUefi.h>

STATIC EFI_STATUS
KUGetInfo (
  IN EFI_FILE_PROTOCOL *File,
  IN EFI_GUID *InformationType,
  IN OUT UINTN *Size,
  OUT VOID **Buffer
  )
{
  EFI_STATUS Status;
  *Buffer = NULL;
  Status = File->GetInfo(File, InformationType, Size, NULL);
  if (Status != EFI_BUFFER_TOO_SMALL) return Status;
  *Buffer = AllocatePool(*Size);
  if (*Buffer == NULL) return EFI_OUT_OF_RESOURCES;
  Status = File->GetInfo(File, InformationType, Size, *Buffer);
  if (EFI_ERROR(Status)) {
    FreePool(*Buffer);
    *Buffer = NULL;
  }
  return Status;
}

STATIC EFI_STATUS
KUSetFileSize (
  IN EFI_FILE_PROTOCOL *File,
  IN UINT64 FileSize
  )
{
  EFI_STATUS Status;
  EFI_FILE_INFO *Info;
  UINTN Size;

  Size = 0;
  Info = NULL;
  Status = KUGetInfo(File, &gEfiFileInfoGuid, &Size, (VOID **)&Info);
  if (EFI_ERROR(Status)) return Status;
  Info->FileSize = FileSize;
  Status = File->SetInfo(File, &gEfiFileInfoGuid, Size, Info);
  FreePool(Info);
  return Status;
}

VOID
KUVolumeList (
  VOID
  )
{
  EFI_HANDLE *Handles;
  UINTN Count;
  UINTN Index;
  EFI_STATUS Status;
  EFI_SIMPLE_FILE_SYSTEM_PROTOCOL *Fs;
  EFI_FILE_PROTOCOL *Root;
  EFI_FILE_SYSTEM_INFO *Info;
  UINTN Size;

  Handles = NULL;
  Count = 0;
  Status = gBS->LocateHandleBuffer(ByProtocol, &gEfiSimpleFileSystemProtocolGuid, NULL, &Count, &Handles);
  if (EFI_ERROR(Status)) {
    Print(L"Simple File System: %r\n", Status);
    return;
  }
  Print(L"File systems: %u; current fs%u:%s\n", Count, gKU.FsIndex, gKU.Cwd);
  for (Index = 0; Index < Count; Index++) {
    Status = gBS->HandleProtocol(Handles[Index], &gEfiSimpleFileSystemProtocolGuid, (VOID **)&Fs);
    if (EFI_ERROR(Status)) continue;
    Status = Fs->OpenVolume(Fs, &Root);
    if (EFI_ERROR(Status)) {
      Print(L" fs%u: open failed: %r\n", Index, Status);
      continue;
    }
    Size = 0;
    Info = NULL;
    Status = KUGetInfo(Root, &gEfiFileSystemInfoGuid, &Size, (VOID **)&Info);
    Print(L" fs%u:%s", Index, Index == gKU.FsIndex ? L" [current]" : L"");
    if (!EFI_ERROR(Status)) {
      CHAR16 Free[64];
      CHAR16 Total[64];
      KUFormatSize(Info->FreeSpace, Free, sizeof(Free));
      KUFormatSize(Info->VolumeSize, Total, sizeof(Total));
      Print(L" %s, %s free of %s, block %u, %s\n",
            Info->VolumeLabel, Free, Total, Info->BlockSize,
            Info->ReadOnly ? L"read-only" : L"writable");
      FreePool(Info);
    } else {
      Print(L" (volume information: %r)\n", Status);
    }
    Root->Close(Root);
  }
  FreePool(Handles);
}

EFI_STATUS
KUListDirectory (
  IN CONST CHAR16 *Path
  )
{
  EFI_STATUS Status;
  EFI_FILE_PROTOCOL *Root;
  EFI_FILE_PROTOCOL *Directory;
  CHAR16 Resolved[K_UEFI_MAX_PATH];
  EFI_FILE_INFO *Info;
  UINTN Size;
  UINTN Capacity;
  UINTN Entries;
  CHAR16 FileSize[64];

  Status = KUResolvePath(Path, Resolved, sizeof(Resolved));
  if (EFI_ERROR(Status)) return Status;
  Status = KUOpenRoot(gKU.FsIndex, &Root);
  if (EFI_ERROR(Status)) return Status;
  Directory = Root;
  if (StrLen(Resolved) > 1) {
    Status = Root->Open(Root, &Directory, Resolved, EFI_FILE_MODE_READ, EFI_FILE_DIRECTORY);
    Root->Close(Root);
    if (EFI_ERROR(Status)) return Status;
  }
  Directory->SetPosition(Directory, 0);
  Entries = 0;
  Print(L"Directory of fs%u:%s\n", gKU.FsIndex, Resolved);
  Capacity = 1024;
  Info = AllocatePool(Capacity);
  if (Info == NULL) {
    Directory->Close(Directory);
    return EFI_OUT_OF_RESOURCES;
  }
  for (;;) {
    Size = Capacity;
    ZeroMem(Info, Capacity);
    Status = Directory->Read(Directory, &Size, Info);
    if (Status == EFI_BUFFER_TOO_SMALL) {
      EFI_FILE_INFO *Larger;
      Larger = ReallocatePool(Capacity, Size, Info);
      if (Larger == NULL) {
        Status = EFI_OUT_OF_RESOURCES;
        break;
      }
      Info = Larger;
      Capacity = Size;
      continue;
    }
    if (EFI_ERROR(Status)) break;
    if (Size == 0) {
      Status = EFI_SUCCESS;
      break;
    }
    if (Info->FileName[0] == L'.' && (Info->FileName[1] == L'\0' || (Info->FileName[1] == L'.' && Info->FileName[2] == L'\0'))) continue;
    if (Info->Attribute & EFI_FILE_DIRECTORY) {
      StrCpyS(FileSize, KU_ARRAY_SIZE(FileSize), L"<DIR>");
    } else {
      KUFormatSize(Info->FileSize, FileSize, sizeof(FileSize));
    }
    Print(L"  %-14s %s%s\n", FileSize, Info->FileName, (Info->Attribute & EFI_FILE_READ_ONLY) ? L" [RO]" : L"");
    Entries++;
  }
  FreePool(Info);
  Directory->Close(Directory);
  Print(L"%u entries\n", Entries);
  return Status;
}

EFI_STATUS
KUReadTextFile (
  IN CONST CHAR16 *Path,
  IN BOOLEAN Hex
  )
{
  EFI_STATUS Status;
  EFI_FILE_PROTOCOL *Root;
  EFI_FILE_PROTOCOL *File;
  CHAR16 Resolved[K_UEFI_MAX_PATH];
  UINT8 *Data;
  UINTN Size;
  UINTN ReadSize;
  UINTN Index;
  UINTN Limit;

  Status = KUResolvePath(Path, Resolved, sizeof(Resolved));
  if (EFI_ERROR(Status)) return Status;
  Status = KUOpenRoot(gKU.FsIndex, &Root);
  if (EFI_ERROR(Status)) return Status;
  Status = Root->Open(Root, &File, Resolved, EFI_FILE_MODE_READ, 0);
  Root->Close(Root);
  if (EFI_ERROR(Status)) return Status;
  Size = 0;
  {
    EFI_FILE_INFO *Info;
    Status = KUGetInfo(File, &gEfiFileInfoGuid, &Size, (VOID **)&Info);
    if (EFI_ERROR(Status)) { File->Close(File); return Status; }
    Size = (UINTN)Info->FileSize;
    FreePool(Info);
  }
  Limit = Hex ? 256 : 1024 * 1024;
  if (Size > Limit) {
    Print(L"Showing the first %u bytes only.\n", Limit);
    Size = Limit;
  }
  Data = AllocatePool(Size + 2);
  if (Data == NULL) { File->Close(File); return EFI_OUT_OF_RESOURCES; }
  ReadSize = Size;
  Status = File->Read(File, &ReadSize, Data);
  File->Close(File);
  if (EFI_ERROR(Status)) { FreePool(Data); return Status; }
  Print(L"File fs%u:%s, %u bytes\n", gKU.FsIndex, Resolved, ReadSize);
  if (Hex) {
    for (Index = 0; Index < ReadSize; Index++) {
      if ((Index & 15) == 0) Print(L"\n%08x  ", Index);
      Print(L"%02x ", Data[Index]);
      if ((Index & 15) == 7) Print(L" ");
      if ((Index & 15) == 15 || Index + 1 == ReadSize) {
        UINTN J;
        UINTN Pad;
        Pad = 15 - (Index & 15);
        for (J = 0; J < Pad; J++) Print(L"   ");
        Print(L" |");
        for (J = Index - (Index & 15); J <= Index; J++) {
          Print(L"%c", (Data[J] >= 32 && Data[J] < 127) ? (CHAR16)Data[J] : L'.');
        }
        Print(L"|");
      }
    }
    Print(L"\n");
  } else {
    Data[ReadSize] = 0;
    Data[ReadSize + 1] = 0;
    if (ReadSize >= 2 && Data[0] == 0xff && Data[1] == 0xfe) {
      Print(L"%s\n", (CHAR16 *)(Data + 2));
    } else {
      for (Index = 0; Index < ReadSize; Index++) {
        CHAR16 C = Data[Index];
        if (C == 0) break;
        if (C >= 32 || C == L'\r' || C == L'\n' || C == L'\t') Print(L"%c", C);
      }
      Print(L"\n");
    }
  }
  FreePool(Data);
  return EFI_SUCCESS;
}

EFI_STATUS
KUWriteTextFile (
  IN CONST CHAR16 *Path,
  IN CONST CHAR16 *Text,
  IN BOOLEAN Append
  )
{
  EFI_STATUS Status;
  EFI_FILE_PROTOCOL *Root;
  EFI_FILE_PROTOCOL *File;
  CHAR16 Resolved[K_UEFI_MAX_PATH];
  CHAR8 *Ascii;
  UINTN Length;
  UINTN Size;

  Status = KUResolvePath(Path, Resolved, sizeof(Resolved));
  if (EFI_ERROR(Status)) return Status;
  Status = KUOpenRoot(gKU.FsIndex, &Root);
  if (EFI_ERROR(Status)) return Status;
  Status = Root->Open(Root, &File, Resolved,
                      EFI_FILE_MODE_READ | EFI_FILE_MODE_WRITE | (Append ? 0 : EFI_FILE_MODE_CREATE), 0);
  if (Status == EFI_NOT_FOUND && Append) {
    Status = Root->Open(Root, &File, Resolved, EFI_FILE_MODE_READ | EFI_FILE_MODE_WRITE | EFI_FILE_MODE_CREATE, 0);
  }
  Root->Close(Root);
  if (EFI_ERROR(Status)) return Status;
  Length = StrLen(Text);
  Ascii = AllocatePool(Length + 1);
  if (Ascii == NULL) { File->Close(File); return EFI_OUT_OF_RESOURCES; }
  for (Size = 0; Size < Length; Size++) Ascii[Size] = (Text[Size] <= 0x7f) ? (CHAR8)Text[Size] : '?';
  Ascii[Length] = 0;
  if (Append) {
    File->SetPosition(File, (UINT64)-1);
  } else {
    File->SetPosition(File, 0);
  }
  Size = Length;
  Status = File->Write(File, &Size, Ascii);
  if (!Append && !EFI_ERROR(Status)) {
    Status = KUSetFileSize(File, Size);
  }
  File->Flush(File);
  File->Close(File);
  FreePool(Ascii);
  return Status;
}

EFI_STATUS
KUMakeDirectory (
  IN CONST CHAR16 *Path
  )
{
  EFI_STATUS Status;
  EFI_FILE_PROTOCOL *Root;
  EFI_FILE_PROTOCOL *Directory;
  CHAR16 Resolved[K_UEFI_MAX_PATH];
  CHAR16 Partial[K_UEFI_MAX_PATH];
  UINTN Index;
  UINTN Length;
  BOOLEAN Last;

  Status = KUResolvePath(Path, Resolved, sizeof(Resolved));
  if (EFI_ERROR(Status)) return Status;
  Status = KUOpenRoot(gKU.FsIndex, &Root);
  if (EFI_ERROR(Status)) return Status;
  StrCpyS(Partial, KU_ARRAY_SIZE(Partial), Resolved);
  Length = StrLen(Partial);
  for (Index = 1; Index <= Length; Index++) {
    if (Partial[Index] != L'\\' && Partial[Index] != L'\0') continue;
    Last = Partial[Index] == L'\0';
    if (!Last) Partial[Index] = L'\0';
    Status = Root->Open(Root, &Directory, Partial, EFI_FILE_MODE_READ | EFI_FILE_MODE_WRITE, EFI_FILE_DIRECTORY);
    if (Status == EFI_NOT_FOUND) {
      Status = Root->Open(Root, &Directory, Partial,
                          EFI_FILE_MODE_READ | EFI_FILE_MODE_WRITE | EFI_FILE_MODE_CREATE, EFI_FILE_DIRECTORY);
    }
    if (!EFI_ERROR(Status)) Directory->Close(Directory);
    if (Last || EFI_ERROR(Status)) break;
    Partial[Index] = L'\\';
  }
  Root->Close(Root);
  return Status;
}

EFI_STATUS
KUDeletePath (
  IN CONST CHAR16 *Path
  )
{
  EFI_STATUS Status;
  EFI_FILE_PROTOCOL *Root;
  EFI_FILE_PROTOCOL *File;
  CHAR16 Resolved[K_UEFI_MAX_PATH];

  if (gKU.Settings.SafeMode) return EFI_SECURITY_VIOLATION;
  Status = KUResolvePath(Path, Resolved, sizeof(Resolved));
  if (EFI_ERROR(Status)) return Status;
  if (StrLen(Resolved) <= 1) return EFI_ACCESS_DENIED;
  Status = KUConfirm(L"This deletes a real file or empty directory from the virtual disk.");
  if (EFI_ERROR(Status)) return Status;
  Status = KUOpenRoot(gKU.FsIndex, &Root);
  if (EFI_ERROR(Status)) return Status;
  Status = Root->Open(Root, &File, Resolved, EFI_FILE_MODE_READ | EFI_FILE_MODE_WRITE, 0);
  Root->Close(Root);
  if (!EFI_ERROR(Status)) {
    Status = File->Delete(File);
  }
  KULog(L"Delete %s: %r", Resolved, Status);
  return Status;
}

EFI_STATUS
KUCopyFile (
  IN CONST CHAR16 *Source,
  IN CONST CHAR16 *Destination
  )
{
  EFI_STATUS Status;
  EFI_FILE_PROTOCOL *Root;
  EFI_FILE_PROTOCOL *Src;
  EFI_FILE_PROTOCOL *Dst;
  CHAR16 SrcPath[K_UEFI_MAX_PATH];
  CHAR16 DstPath[K_UEFI_MAX_PATH];
  EFI_FILE_INFO *Info;
  UINTN InfoSize;
  UINT8 *Buffer;
  UINTN Size;
  UINTN Total;

  Status = KUConfirm(L"Copy a file on the writable virtual filesystem?");
  if (EFI_ERROR(Status)) return Status;
  Status = KUResolvePath(Source, SrcPath, sizeof(SrcPath));
  if (EFI_ERROR(Status)) return Status;
  Status = KUResolvePath(Destination, DstPath, sizeof(DstPath));
  if (EFI_ERROR(Status)) return Status;
  Status = KUOpenRoot(gKU.FsIndex, &Root);
  if (EFI_ERROR(Status)) return Status;
  Status = Root->Open(Root, &Src, SrcPath, EFI_FILE_MODE_READ, 0);
  if (EFI_ERROR(Status)) { Root->Close(Root); return Status; }
  InfoSize = 0;
  Info = NULL;
  Status = KUGetInfo(Src, &gEfiFileInfoGuid, &InfoSize, (VOID **)&Info);
  if (EFI_ERROR(Status) || Info->FileSize > 64 * 1024 * 1024) {
    if (Info) FreePool(Info);
    Src->Close(Src); Root->Close(Root);
    return EFI_BAD_BUFFER_SIZE;
  }
  Size = (UINTN)Info->FileSize;
  FreePool(Info);
  Buffer = AllocatePool(Size ? Size : 1);
  if (Buffer == NULL) { Src->Close(Src); Root->Close(Root); return EFI_OUT_OF_RESOURCES; }
  Total = Size;
  Status = Src->Read(Src, &Total, Buffer);
  Src->Close(Src);
  if (!EFI_ERROR(Status)) {
    Status = Root->Open(Root, &Dst, DstPath, EFI_FILE_MODE_READ | EFI_FILE_MODE_WRITE | EFI_FILE_MODE_CREATE, 0);
    if (!EFI_ERROR(Status)) {
      Size = Total;
      Status = Dst->Write(Dst, &Size, Buffer);
      if (!EFI_ERROR(Status)) {
        Status = KUSetFileSize(Dst, Size);
      }
      Dst->Flush(Dst);
      Dst->Close(Dst);
    }
  }
  Root->Close(Root);
  FreePool(Buffer);
  KULog(L"Copy %s to %s: %r", SrcPath, DstPath, Status);
  return Status;
}

EFI_STATUS
KUMoveFile (
  IN CONST CHAR16 *Source,
  IN CONST CHAR16 *Destination
  )
{
  EFI_STATUS Status;
  if (gKU.Settings.SafeMode) return EFI_SECURITY_VIOLATION;
  Status = KUCopyFile(Source, Destination);
  if (!EFI_ERROR(Status)) Status = KUDeletePath(Source);
  return Status;
}

VOID
KUVariableList (
  IN CONST CHAR16 *Filter
  )
{
  CHAR16 *Name;
  UINTN NameSize;
  UINTN Capacity;
  EFI_GUID Guid;
  EFI_STATUS Status;
  UINTN Count;
  UINTN Size;
  UINT32 Attributes;

  Capacity = 1024 * sizeof(CHAR16);
  Name = AllocateZeroPool(Capacity);
  if (Name == NULL) return;
  ZeroMem(&Guid, sizeof(Guid));
  Count = 0;
  Print(L" #  Size      Attributes Name / GUID\n");
  for (;;) {
    NameSize = Capacity;
    Status = gRT->GetNextVariableName(&NameSize, Name, &Guid);
    if (Status == EFI_BUFFER_TOO_SMALL) {
      CHAR16 *Larger;
      Larger = ReallocatePool(Capacity, NameSize, Name);
      if (Larger == NULL) {
        FreePool(Name);
        return;
      }
      Name = Larger;
      Capacity = NameSize;
      continue;
    }
    if (EFI_ERROR(Status)) break;
    Size = 0;
    if (gRT->GetVariable(Name, &Guid, &Attributes, &Size, NULL) != EFI_BUFFER_TOO_SMALL) {
      Size = 0;
      Attributes = 0;
    }
    if (Filter == NULL || *Filter == L'\0' || KUStrContains(Name, Filter)) {
      Print(L"%3u %8u 0x%08x %s\n    %g\n", Count, Size, Attributes, Name, &Guid);
      Count++;
    }
  }
  if (Status == EFI_NOT_FOUND) Status = EFI_SUCCESS;
  Print(L"%u matching variables; enumeration result %r\n", Count, Status);
  FreePool(Name);
}

EFI_STATUS
KUShowVariable (
  IN CONST CHAR16 *Name
  )
{
  EFI_STATUS Status;
  EFI_GUID Guid;
  UINTN Size;
  UINT32 Attributes;
  UINT8 *Data;
  UINTN Index;
  BOOLEAN Private;

  Private = FALSE;
  CopyGuid(&Guid, &gEfiGlobalVariableGuid);
  Size = 0;
  Status = gRT->GetVariable((CHAR16 *)Name, &Guid, &Attributes, &Size, NULL);
  if (Status == EFI_NOT_FOUND) {
    CopyGuid(&Guid, &gKUefiVendorGuid);
    Status = gRT->GetVariable((CHAR16 *)Name, &Guid, &Attributes, &Size, NULL);
    Private = TRUE;
  }
  if (Status != EFI_BUFFER_TOO_SMALL) return Status;
  Data = AllocatePool(Size);
  if (Data == NULL) return EFI_OUT_OF_RESOURCES;
  Status = gRT->GetVariable((CHAR16 *)Name, &Guid, &Attributes, &Size, Data);
  if (!EFI_ERROR(Status)) {
    Print(L"Variable %s\nGUID %g (%s)\nSize %u, attributes 0x%x\n", Name, &Guid, Private ? L"K-UEFI" : L"UEFI global", Size, Attributes);
    for (Index = 0; Index < Size && Index < 512; Index++) {
      if ((Index & 15) == 0) Print(L"\n%08x  ", Index);
      Print(L"%02x ", Data[Index]);
    }
    if (Size > 512) Print(L"\n... truncated ...");
    Print(L"\n");
  }
  FreePool(Data);
  return Status;
}

EFI_STATUS
KUSetPrivateVariable (
  IN CONST CHAR16 *Name,
  IN CONST CHAR16 *HexData
  )
{
  EFI_STATUS Status;
  UINT8 *Data;
  UINTN Length;
  UINTN Count;
  UINTN Index;
  UINTN Digit;
  UINT8 Value;
  UINT8 Nibble;

  if (Name == NULL || *Name == L'\0' || HexData == NULL) return EFI_INVALID_PARAMETER;
  Length = StrLen(HexData);
  Data = AllocateZeroPool(Length / 2 + 1);
  if (Data == NULL) return EFI_OUT_OF_RESOURCES;
  Count = 0;
  Value = 0;
  Digit = 0;
  for (Index = 0; Index < Length; Index++) {
    CHAR16 C = HexData[Index];
    if (C == L' ' || C == L':' || C == L'-') continue;
    if (C >= L'0' && C <= L'9') Nibble = (UINT8)(C - L'0');
    else if (C >= L'a' && C <= L'f') Nibble = (UINT8)(C - L'a' + 10);
    else if (C >= L'A' && C <= L'F') Nibble = (UINT8)(C - L'A' + 10);
    else { FreePool(Data); return EFI_INVALID_PARAMETER; }
    Value = (UINT8)((Value << 4) | Nibble);
    Digit++;
    if (Digit == 2) { Data[Count++] = Value; Value = 0; Digit = 0; }
  }
  if (Digit != 0) { FreePool(Data); return EFI_INVALID_PARAMETER; }
  Status = KUConfirm(L"Write a variable in the private K-UEFI NVRAM namespace?");
  if (!EFI_ERROR(Status)) {
    Status = gRT->SetVariable((CHAR16 *)Name, &gKUefiVendorGuid,
                              EFI_VARIABLE_NON_VOLATILE | EFI_VARIABLE_BOOTSERVICE_ACCESS | EFI_VARIABLE_RUNTIME_ACCESS,
                              Count, Data);
  }
  FreePool(Data);
  KULog(L"Set private variable %s: %r", Name, Status);
  return Status;
}

EFI_STATUS
KUDeletePrivateVariable (
  IN CONST CHAR16 *Name
  )
{
  EFI_STATUS Status;
  if (gKU.Settings.SafeMode) return EFI_SECURITY_VIOLATION;
  Status = KUConfirm(L"Delete a variable from the private K-UEFI NVRAM namespace?");
  if (!EFI_ERROR(Status)) Status = gRT->SetVariable((CHAR16 *)Name, &gKUefiVendorGuid, 0, 0, NULL);
  KULog(L"Delete private variable %s: %r", Name, Status);
  return Status;
}

/*
 * Main/scan.c
 * Code related to scanning for boot loaders
 *
 * Copyright (c) 2006-2010 Christoph Pfisterer
 * All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions are
 * met:
 *
 *  * Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 *
 *  * Redistributions in binary form must reproduce the above copyright
 *    notice, this list of conditions and the following disclaimer in the
 *    documentation and/or other materials provided with the
 *    distribution.
 *
 *  * Neither the name of Christoph Pfisterer nor the names of the
 *    contributors may be used to endorse or promote products derived
 *    from this software without specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
 * "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
 * LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR
 * A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT
 * OWNER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
 * SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT
 * LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,
 * DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY
 * THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 * (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
 * OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */
/*
 * Modifications for rEFInd Copyright (c) 2012-2023 Roderick W. Smith
 *
 * Modifications distributed under the terms of the GNU General Public
 * License (GPL) version 3 (GPLv3), or (at your option) any later version.
 */
/**
** Modified for RefindPlus
** Copyright (c) 2020-2026 Dayo Akanji (sf.net/u/dakanji/profile)
**
** Modifications distributed under the preceding terms.
**/

#include "global.h"
#include "config.h"
#include "lib.h"
#include "mok.h"
#include "icns.h"
#include "menu.h"
#include "scan.h"
#include "linux.h"
#include "apple.h"
#include "install.h"
#include "screenmgt.h"
#include "mystrings.h"
#include "snapshots.h"
#include "launch_efi.h"
#include "launch_legacy.h"
#include "driver_support.h"
#include "security_policy.h"
#include "../include/refit_call_wrapper.h"

#define IPXE_NAME          L"\\efi\\tools\\ipxe.efi"
#define IPXE_DISCOVER_NAME L"\\efi\\tools\\ipxe_discover.efi"


EFI_GUID GlobalGuid = EFI_GLOBAL_VARIABLE;

#if REFIT_DEBUG > 0
static CHAR16  *Spacer   = L"                          ";

BOOLEAN  LogNewLine      = FALSE;
#endif

BOOLEAN  HasMacOS        = FALSE;
BOOLEAN  GotLoader       = FALSE;
BOOLEAN  DisplayLoader   = FALSE;
BOOLEAN  ScanningLoaders = FALSE;

extern UINTN                  WholeDiskCount;
extern UINTN                  MemTestEntryItemsCount;
extern UINTN                  NetBootEntryItemsCount;
extern UINTN                  ShellEntryItemsCount;
extern UINTN                  MOKEntryItemsCount;
extern UINTN                  GDiskEntryItemsCount;
extern UINTN                  GPTSyncEntryItemsCount;
extern UINTN                  FwUpdateEntryItemsCount;

extern LOADER_ENTRY         **MemTestEntryItems;
extern LOADER_ENTRY         **NetBootEntryItems;
extern LOADER_ENTRY         **ShellEntryItems;
extern LOADER_ENTRY         **MOKEntryItems;
extern LOADER_ENTRY         **GDiskEntryItems;
extern LOADER_ENTRY         **GPTSyncEntryItems;
extern LOADER_ENTRY         **FwUpdateEntryItems;


// Structure used to hold boot loader filenames and time stamps
// in a linked list ... For sorting entries within a directory.
struct
LOADER_LIST {
    CHAR16              *FileName;
    EFI_TIME             TimeStamp;
    struct LOADER_LIST  *NextEntry;
};


/**
Entry->OSType List:
- '2' : OS2
- 'B' : BSD
- 'C' : Clover
- 'E' : ELILO
- 'G' : GRUB
- 'H' : Haiku
- 'L' : Linux Stub
- 'M' : Mac OS
- 'N' : IPXE
- 'O' : OpenCore
- 'R' : RefitVariant
- 'S' : SDBoot
- 'W' : Windows
- 'X' : XOM
**/

#if REFIT_DEBUG > 0
static
BOOLEAN IsToolSet (
    UINTN    ToolTag
) {
    UINTN    i;
    BOOLEAN  ToolSet;


    ToolSet = FALSE;
    for (i = 0; i < NUM_TOOLS; i++) {
        if (GlobalConfig.ShowTools[i] == ToolTag) {
            ToolSet = TRUE;

            break;
        }
    }

    return ToolSet;
} // static BOOLEAN IsToolSet()
#endif


static
VOID GetBaseEntry (
    REFIT_MENU_SCREEN  *Screen,
    CHAR16            **InMainName,
    CHAR16             *InTokenName OPTIONAL,
    BOOLEAN             LogStartLine
) {
    CHAR16             *TmpName;
    CHAR16             *KernTag;
    CHAR16             *StrKern;


    KernTag = (
        GlobalConfig.FoldLinuxKernels
    ) ? StrDuplicate (
        L" : Current Default Kernel"
    ) : NULL;

    StrKern = (
        KernTag != NULL
    ) ? KernTag :  L"";

    TmpName = (
        InTokenName != NULL
    ) ? PoolPrint (
        L"%s%s", InTokenName, StrKern
    ) : NULL;

    MY_FREE_POOL(*InMainName);
    *InMainName = (
        InTokenName != NULL
    ) ? CapitalisedCase (
        TmpName, TRUE
    ) : StrDuplicate (
        L"Load Instance: Linux"
    );

    if (LogStartLine) {
        #if REFIT_DEBUG > 0
        ALT_LOG(1, LOG_LINE_NORMAL,
            L"Append Menu Entry to %s  -  Boot with Default Options%s",
            Screen->Title, StrKern
        );
        #endif
    }

    MY_FREE_POOL(TmpName);
    MY_FREE_POOL(KernTag);
} // static VOID GetBaseEntry()

static
BOOLEAN IsInstallerMac (
    REFIT_VOLUME *Volume
) {
    BOOLEAN       MacInstaller;


    MacInstaller = (
        IsStriStr (Volume->VolName, L"Install Mac OS") ||
        IsStriStr (Volume->VolName, L"Install macOS")  ||
        IsStriStr (Volume->VolName, L"Install OS X")   ||
        IsStriStr (Volume->VolName, L"OS X Install")   ||
        IsStriStr (Volume->VolName, L"macOS Install")  ||
        IsStriStr (Volume->VolName, L"Mac OS Install")
    );

    return MacInstaller;
} // static BOOLEAN IsInstallerMac()

static
VOID VetCSR (VOID) {
    #if REFIT_DEBUG > 0
    BOOLEAN CheckMute = FALSE;
    #endif

    EFI_STATUS  Status;
    UINTN       CsrLength;
    UINT32     *ReturnValue;


    #if REFIT_DEBUG > 0
    MY_MUTELOGGER_SET;
    #endif
    // Check the NVRAM for previously set values ... Expecting an error
    Status = EfivarGetRaw (
        &AppleBootGuid, L"csr-active-config",
        (VOID **) &ReturnValue, &CsrLength
    );
    if (!EFI_ERROR(Status)) {
        // No Error ... Clear the Variable (Basically Enable SIP/SSV)
        EfivarSetRaw (
            &AppleBootGuid, L"csr-active-config",
            NULL, 0, TRUE
        );
    }
    #if REFIT_DEBUG > 0
    MY_MUTELOGGER_OFF;
    #endif
} // static VOID VetCSR()

CHAR16 * GetShowName (
    IN CHAR16 *LinuxName
) {
    if (0);
    else if (MyStriCmp (LinuxName, L"LinuxMint")) return StrDuplicate(L"Mint"    );
    else if (IsStriStr (LinuxName, L"Opensuse" )) return StrDuplicate(L"OpenSUSE");
    else if (MyStriCmp (LinuxName, L"SteamOS"  )) return StrDuplicate(L"Steam OS");
    else if (MyStriCmp (LinuxName, L"Zorin"    )) return StrDuplicate(L"Zorin OS");
    else if (MyStriCmp (LinuxName, L"MX"       )) return StrDuplicate(L"MX Linux");
    else if (MyStriCmp (LinuxName, L"Pop"      )) return StrDuplicate(L"Pop!_OS" );
    else if (MyStriCmp (LinuxName, L"SUSE"     )) return StrDuplicate(L"SUSE"    );
    else {
        return CapitalisedCase (
            LinuxName, FALSE
        );
    }
} // CHAR16 * GetShowName()

// Creates a copy of a menu screen.
// Returns a pointer to the copy of the menu screen.
REFIT_MENU_SCREEN * CopyMenuScreen (
    REFIT_MENU_SCREEN *Entry
) {
    UINTN              i;
    REFIT_MENU_SCREEN *NewEntry;


    if (Entry == NULL) {
        return NULL;
    }

    NewEntry = AllocateZeroPool (
        sizeof (REFIT_MENU_SCREEN)
    );
    if (NewEntry == NULL) {
        return NULL;
    }

    NewEntry->Title = (
        Entry->Title == NULL
    ) ? Entry->Title : StrDuplicate (
        Entry->Title
    );

    if (Entry->TitleImage != NULL) {
        NewEntry->TitleImage = egCopyImage (
            Entry->TitleImage
        );
    }

    NewEntry->InfoLineCount = Entry->InfoLineCount;
    if (NewEntry->InfoLineCount > 0) {
        NewEntry->InfoLines = (CHAR16 **) AllocateZeroPool (
            Entry->InfoLineCount * sizeof (CHAR16 *)
        );
        for (i = 0; i < Entry->InfoLineCount && NewEntry->InfoLines; i++) {
            NewEntry->InfoLines[i] = (
                Entry->InfoLines[i] == NULL
            ) ? Entry->InfoLines[i] : StrDuplicate (
                Entry->InfoLines[i]
            );
        } // for
    }

    NewEntry->EntryCount = Entry->EntryCount;
    if (NewEntry->EntryCount > 0) {
        NewEntry->Entries = (REFIT_MENU_ENTRY **) AllocateZeroPool (
            Entry->EntryCount * (sizeof (REFIT_MENU_ENTRY *))
        );
        for (i = 0; i < Entry->EntryCount && NewEntry->Entries; i++) {
            AddMenuEntryCopy (NewEntry, Entry->Entries[i]);
        } // for
    }

    NewEntry->TimeoutSeconds = Entry->TimeoutSeconds;
    NewEntry->TimeoutText = (
        Entry->TimeoutText == NULL
    ) ? Entry->TimeoutText : StrDuplicate (
        Entry->TimeoutText
    );

    NewEntry->Hint1 = (
        Entry->Hint1 == NULL
    ) ? Entry->Hint1 : StrDuplicate (
        Entry->Hint1
    );
    NewEntry->Hint2 = (
        Entry->Hint2 == NULL
    ) ? Entry->Hint2 : StrDuplicate (
        Entry->Hint2
    );

    return NewEntry;
} // REFIT_MENU_SCREEN * CopyMenuScreen()

// Creates a copy of a menu entry. Intended to enable moving a stack-based
// menu entry (such as the ones for the "reboot" and "exit" functions)
// to the heap. This enables easier deletion of the whole set
// of menu entries when re-scanning.
// Returns a pointer to the copy of the menu entry.
REFIT_MENU_ENTRY * CopyMenuEntry (
    REFIT_MENU_ENTRY *Entry
) {
    REFIT_MENU_ENTRY *NewEntry;


    if (Entry == NULL) {
        // Early Return
        return NULL;
    }

    NewEntry = AllocateZeroPool (
        sizeof (REFIT_MENU_ENTRY)
    );
    if (NewEntry == NULL) {
        // Early Return
        return NULL;
    }

    NewEntry->Tag         =  Entry->Tag;
    NewEntry->Row         =  Entry->Row;
    NewEntry->ShortcutKey =  Entry->ShortcutKey;
    NewEntry->Title       = (Entry->Title      != NULL) ? StrDuplicate   (Entry->Title)      : NULL;
    NewEntry->Image       = (Entry->Image      != NULL) ? egCopyImage    (Entry->Image)      : NULL;
    NewEntry->BadgeImage  = (Entry->BadgeImage != NULL) ? egCopyImage    (Entry->BadgeImage) : NULL;
    NewEntry->SubScreen   = (Entry->SubScreen  != NULL) ? CopyMenuScreen (Entry->SubScreen)  : NULL;

    return NewEntry;
} // REFIT_MENU_ENTRY * CopyMenuEntry()

// Convenience function to create a copy of a loader entry.
// Returns a pointer to the copy of the entry.
LOADER_ENTRY * CopyLoaderEntry (
    IN LOADER_ENTRY *Entry
) {
    return InitializeLoaderEntry (Entry);
} // LOADER_ENTRY * CopyLoaderEntry()

// Creates a new LOADER_ENTRY data structure and populates
// it with default values from the specified Entry,
// or NULL values if Entry is unspecified (NULL).
// Returns a pointer to the new data structure,
// or NULL if it could not be allocated
LOADER_ENTRY * InitializeLoaderEntry (
    IN LOADER_ENTRY *Entry
) {
    LOADER_ENTRY    *NewEntry;


    NewEntry = AllocateZeroPool (
        sizeof (LOADER_ENTRY)
    );
    if (NewEntry == NULL) {
        // Early Return
        return NULL;
    }

    NewEntry->Enabled       =       TRUE;
    NewEntry->EfiLoaderPath =       NULL;
    NewEntry->me.Title      =       NULL;
    NewEntry->me.Tag        = TAG_LOADER;

    if (Entry != NULL) {
        NewEntry->OSType          =  Entry->OSType;
        NewEntry->Volume          =  Entry->Volume;
        NewEntry->EfiBootNum      =  Entry->EfiBootNum;
        NewEntry->UseGraphicsMode =  Entry->UseGraphicsMode;
        NewEntry->LoaderPath      = (Entry->LoaderPath    != NULL) ? StrDuplicate        (Entry->LoaderPath)    : NULL;
        NewEntry->InitrdPath      = (Entry->InitrdPath    != NULL) ? StrDuplicate        (Entry->InitrdPath)    : NULL;
        NewEntry->LoadOptions     = (Entry->LoadOptions   != NULL) ? StrDuplicate        (Entry->LoadOptions)   : NULL;
        NewEntry->EfiLoaderPath   = (Entry->EfiLoaderPath != NULL) ? DuplicateDevicePath (Entry->EfiLoaderPath) : NULL;
    }

    return NewEntry;
} // LOADER_ENTRY *InitializeLoaderEntry()

// Prepare a REFIT_MENU_SCREEN data structure for a subscreen entry. This sets up
// the default entry that launches the boot loader using the same options as the
// Main Entry. Subsequent options can be added by the calling function.
// If a subscreen already exists in the Entry passed to this function,
// it is left unchanged and a pointer to it is returned.
// Returns a pointer to the new subscreen data structure,
// or NULL if there were problems with allocating memory.
REFIT_MENU_SCREEN * InitializeSubScreen (
    IN LOADER_ENTRY   *Entry
) {
    #if REFIT_DEBUG > 0
    BOOLEAN            CheckMute = FALSE;
    #endif

    UINTN              i;
    CHAR16            *NameOS;        // Do *NOT* Free
    CHAR16            *TmpStr;
    CHAR16            *TmpName;
    CHAR16            *FileName;
    CHAR16            *ShowName;      // Do *NOT* Free
    CHAR16            *LinuxName;
    CHAR16            *SearchName;
    CHAR16            *DisplayName;
    CHAR16            *RawOptions;
    BOOLEAN            CheckFlag;
    BOOLEAN            Found;
    LOADER_ENTRY      *SubEntry;
    REFIT_MENU_SCREEN *SubScreen;


    if (Entry->me.SubScreen != NULL) {
        // Existing subscreen ... Early Return ... Add new entry later.
        return CopyMenuScreen (
            Entry->me.SubScreen
        );
    }

    // No subscreen yet ... Initialize default entry
    SubScreen = AllocateZeroPool (
        sizeof (REFIT_MENU_SCREEN)
    );
    if (SubScreen == NULL) {
        // Early Return
        return NULL;
    }

    if (GlobalConfig.SyncAPFS                           &&
        Entry->Volume->FSType  == FS_TYPE_APFS          &&
        Entry->Volume->VolRole == APFS_VOLUME_ROLE_PREBOOT
    ) {
        DisplayName = GetVolumeGroupName (
            Entry->LoaderPath,
            Entry->Volume
        );
    }
    else {
        DisplayName = NULL;
    }

    FileName = (Entry->LoaderPath != NULL) ? Basename (Entry->LoaderPath) : NULL;
    TmpStr   = (Entry->Title      != NULL) ? Entry->Title                 : FileName;
    TmpName  = (DisplayName       != NULL) ? DisplayName                  : Entry->Volume->VolName;
    SubScreen->Title = PoolPrint (
        L"Boot Options for %s%s%s%s%s",
        TmpStr,
        SetVolJoin (TmpStr, TRUE                          ),
        SetVolKind (TmpStr, TmpName, Entry->Volume->FSType),
        SetVolFlag (TmpStr, TmpName                       ),
        SetVolType (TmpStr, TmpName, Entry->Volume->FSType)
    );

    do {
        #if REFIT_DEBUG > 0
        ALT_LOG(1, LOG_THREE_STAR_MID,
            L"Build SubScreen:- '%s'",
            SubScreen->Title
        );
        #endif

        SubScreen->TitleImage = egCopyImage (
            Entry->me.Image
        );

        // Default Entry
        SubEntry = CopyLoaderEntry (Entry);
        if (SubEntry == NULL) {
            break;
        }

        NameOS = NULL;

        if (0);
        else if (Entry->OSType == 'M') {
            NameOS = (
                IsInstallerMac (Entry->Volume)
            ) ? L"Instance: Mac OS Installer" : L"Instance: Mac OS";
        }
        else if (Entry->OSType == 'W') {
            if (MyStrStr (
                SubScreen->Title, L"Legacy"
            )) {
                NameOS = (MyStrStr (SubScreen->Title, L"Legacy -"))
                    ? L"Instance: Windows (Legacy - NT/XP)"
                    : L"Instance: Windows (Legacy)";
            }
            else if (MyStrStr (
                SubScreen->Title, L"UEFI"
            )) {
                NameOS = L"Instance: Windows (UEFI)";
            }
            else {
                NameOS = L"Instance: Windows";
            }
        }
        else if (
            Entry->OSType == 'L' ||
            Entry->OSType == 'E' ||
            Entry->OSType == 'G' ||
            Entry->OSType == 'S'
        ) {
            Found = FALSE;

            CheckFlag = (
                !IsStriStr (SubScreen->Title, L"vmlinuz") &&
                !IsStriStr (SubScreen->Title, L"bzImage") &&
                !IsStriStr (SubScreen->Title, L"Manual Stanza:")
            );

            if (CheckFlag) {
                i = 0;
                while (!Found) {
                    LinuxName = FindCommaDelimited (
                        MAIN_LINUX_DISTROS, i++
                    );
                    if (LinuxName == NULL) break;

                    ShowName = GetShowName (
                        LinuxName
                    );

                    SearchName = PoolPrint (
                        L"- %s", ShowName
                    );
                    if (FindSubStr (
                        SubScreen->Title, SearchName
                    )) {
                        MY_FREE_POOL(DisplayName);

                        if (Entry->OSType == 'L') {
                            DisplayName = PoolPrint (
                                L"Instance: Linux - %s",
                                ShowName
                            );

                            if (Entry->Volume->OSIconName == NULL) {
                                Entry->Volume->OSIconName = StrDuplicate (ShowName);
                                ToLower (Entry->Volume->OSIconName);
                            }
                        }
                        else if (Entry->OSType == 'G') {
                            DisplayName = PoolPrint (
                                L"Instance: Linux via Grub - %s",
                                ShowName
                            );
                        }
                        else if (Entry->OSType == 'S') {
                            DisplayName = PoolPrint (
                                L"Instance: Linux via SDBoot - %s",
                                ShowName
                            );
                        }
                        else {
                            DisplayName = PoolPrint (
                                L"Instance: Linux via Elilo - %s",
                                ShowName
                            );
                        }

                        NameOS = DisplayName;
                        Found  =        TRUE;
                    }

                    MY_FREE_POOL(ShowName);
                    MY_FREE_POOL(LinuxName);
                    MY_FREE_POOL(SearchName);
                } // while
            } // if CheckFlag

            if (!Found) {
                if (0);
                else if (Entry->OSType == 'L') NameOS = L"Instance: Linux" ;
                else if (Entry->OSType == 'E') NameOS = L"Instance: Elilo" ;
                else if (Entry->OSType == 'G') NameOS = L"Instance: Grub"  ;
                else if (Entry->OSType == 'S') NameOS = L"Instance: SDBoot";
            }
        }
        else if (Entry->OSType == 'R'                    ) NameOS = L"Instance: RefindPlus";
        else if (Entry->OSType == 'O'                    ) NameOS = L"Instance: OpenCore"  ;
        else if (Entry->OSType == 'C'                    ) NameOS = L"Instance: Clover"    ;
        else if (MyStrStr (SubScreen->Title, L"Clover"  )) NameOS = L"Instance: Clover"    ;
        else if (MyStrStr (SubScreen->Title, L"OpenCore")) NameOS = L"Instance: OpenCore"  ;

        if (NameOS == NULL) {
            NameOS = Entry->Title;
        }

        SubEntry->me.Title = PoolPrint (
            L"Load %s with Default Options",
            NameOS
        );

        if (SubEntry->InitrdPath != NULL) {
            RawOptions = SubEntry->LoadOptions;
            SubEntry->LoadOptions = AddInitrdToOptions (
                RawOptions, SubEntry->InitrdPath
            );
            MY_FREE_POOL(RawOptions);
        }

        #if REFIT_DEBUG > 0
        if (Entry->OSType == 'L') {
            MY_MUTELOGGER_SET;
        }
        #endif
        AddMenuEntry (SubScreen, (REFIT_MENU_ENTRY *) SubEntry);
        #if REFIT_DEBUG > 0
        if (Entry->OSType == 'L') {
            MY_MUTELOGGER_OFF;
        }
        #endif
    } while (0); // This 'loop' only runs once

    SubScreen->Hint1 = StrDuplicate (SUBSCREEN_HINT1);
    SubScreen->Hint2 = StrDuplicate (
        (
            GlobalConfig.HideUIFlags & HIDEUI_FLAG_EDITOR
        ) ? SUBSCREEN_HINT2_NO_EDITOR : SUBSCREEN_HINT2
    );

    MY_FREE_POOL(FileName);
    MY_FREE_POOL(DisplayName);

    return SubScreen;
} // REFIT_MENU_SCREEN *InitializeSubScreen()

VOID GenerateSubScreen (
    IN OUT LOADER_ENTRY     *Entry,
    IN     REFIT_VOLUME     *Volume,
    IN     BOOLEAN           GenerateReturn
) {
    UINTN                    i;
    UINTN                    TokenCount;
    CHAR16                  *InitrdName;
    CHAR16                  *OptionsBase;
    CHAR16                  *KernelVersion;
    CHAR16                 **TokenList;
    BOOLEAN                  UseSysAPFS;
    REFIT_FILE              *File;
    LOADER_ENTRY            *SubEntry;
    REFIT_VOLUME            *DiagVolume;
    REFIT_MENU_SCREEN       *SubScreen;


    LOG_SEP(L"X");
    LOG_INCREMENT();
    BREAD_CRUMB(L"%a:  A - MAIN START", __func__);

    // Create Submenu
    if (StrLen (
        Entry->Title
    ) == 0) {
        MY_FREE_POOL(Entry->Title);
    }

    SubScreen = InitializeSubScreen (Entry);
    if (SubScreen == NULL) {
        BREAD_CRUMB(L"%a:  A 1 MAIN END - VOID", __func__);
        LOG_DECREMENT();
        LOG_SEP(L"X");

        return;
    }

    // Loader Specific Submenu Entries
    if (Entry->OSType == 'M') {        // Entries for Mac OS
        LOG_SEP(L"X");
        BREAD_CRUMB(L"%a:  A1 - OSType M:- START", __func__);

        #if defined (EFIX64)
        SubEntry = CopyLoaderEntry (
            Entry
        );
        if (SubEntry != NULL) {
            SubEntry->me.Title        = StrDuplicate (L"Load Instance: Mac OS with a 64-bit Kernel");
            SubEntry->LoadOptions     = StrDuplicate (L"arch=x86_64");
            SubEntry->UseGraphicsMode = GlobalConfig.GraphicsFor & GRAPHICS_FOR_OSX;

            AddMenuEntry (SubScreen, (REFIT_MENU_ENTRY *) SubEntry);
        }
        #endif

        #if defined(EFIX64) || defined(EFI32)
        SubEntry = CopyLoaderEntry (
            Entry
        );
        if (SubEntry != NULL) {
            SubEntry->me.Title = StrDuplicate (
                L"Load Instance: Mac OS with a 32-bit Kernel"
            );
            SubEntry->LoadOptions = StrDuplicate (L"arch=i386");
            SubEntry->UseGraphicsMode = GlobalConfig.GraphicsFor & GRAPHICS_FOR_OSX;

            AddMenuEntry (SubScreen, (REFIT_MENU_ENTRY *) SubEntry);
        }
        #endif

        SubEntry = CopyLoaderEntry (
            Entry
        );
        if (SubEntry != NULL) {
            SubEntry->me.Title = StrDuplicate (
                L"Load Instance: Mac OS in Mode - Verbose"
            );
            SubEntry->LoadOptions = StrDuplicate (L"-v");
            SubEntry->UseGraphicsMode = FALSE;

            AddMenuEntry (SubScreen, (REFIT_MENU_ENTRY *) SubEntry);
        }

        #if defined (EFIX64)
        SubEntry = CopyLoaderEntry (
            Entry
        );
        if (SubEntry != NULL) {
            SubEntry->me.Title = StrDuplicate (
                L"Load Instance: Mac OS in Mode - Verbose (64-bit)"
            );
            SubEntry->LoadOptions = StrDuplicate (L"-v arch=x86_64");
            SubEntry->UseGraphicsMode = FALSE;

            AddMenuEntry (SubScreen, (REFIT_MENU_ENTRY *) SubEntry);
        }
        #endif

        #if defined(EFIX64) || defined(EFI32)
        SubEntry = CopyLoaderEntry (
            Entry
        );
        if (SubEntry != NULL) {
            SubEntry->me.Title = StrDuplicate (
                L"Load Instance: Mac OS in Mode - Verbose (32-bit)"
            );
            SubEntry->LoadOptions = StrDuplicate (L"-v arch=i386");
            SubEntry->UseGraphicsMode = FALSE;

            AddMenuEntry (SubScreen, (REFIT_MENU_ENTRY *) SubEntry);
        }
        #endif

        if (!(GlobalConfig.HideUIFlags & HIDEUI_FLAG_SAFEMODE)) {
            SubEntry = CopyLoaderEntry (Entry);
            if (SubEntry != NULL) {
                SubEntry->me.Title = StrDuplicate (
                    L"Load Instance: Mac OS in Mode - Safe (Laconic)"
                );
                SubEntry->LoadOptions = StrDuplicate (L"-x");
                SubEntry->UseGraphicsMode = FALSE;

                AddMenuEntry (SubScreen, (REFIT_MENU_ENTRY *) SubEntry);
            }
            SubEntry = CopyLoaderEntry (Entry);
            if (SubEntry != NULL) {
                SubEntry->me.Title = StrDuplicate (
                    L"Load Instance: Mac OS in Mode - Safe (Verbose)"
                );
                SubEntry->LoadOptions = StrDuplicate (L"-v -x");
                SubEntry->UseGraphicsMode = FALSE;

                AddMenuEntry (SubScreen, (REFIT_MENU_ENTRY *) SubEntry);
            }
        } // if !(GlobalConfig.HideUIFlags & HIDEUI_FLAG_SAFEMODE)

        if (!(GlobalConfig.HideUIFlags & HIDEUI_FLAG_SINGLEUSER)) {
            SubEntry = CopyLoaderEntry (Entry);
            if (SubEntry != NULL) {
                SubEntry->me.Title = StrDuplicate (
                    L"Load Instance: Mac OS in Mode - SingleUser (Laconic)"
                );
                SubEntry->LoadOptions = StrDuplicate (L"-s");
                SubEntry->UseGraphicsMode = FALSE;

                AddMenuEntry (SubScreen, (REFIT_MENU_ENTRY *) SubEntry);
            }
            SubEntry = CopyLoaderEntry (
                Entry
            );
            if (SubEntry != NULL) {
                SubEntry->me.Title = StrDuplicate (
                    L"Load Instance: Mac OS in Mode - SingleUser (Verbose)"
                );
                SubEntry->LoadOptions = StrDuplicate (L"-v -s");
                SubEntry->UseGraphicsMode = FALSE;

                AddMenuEntry (SubScreen, (REFIT_MENU_ENTRY *) SubEntry);
            }
        } // if !(GlobalConfig.HideUIFlags & HIDEUI_FLAG_SINGLEUSER)

        // Check for Apple Hardware Diagnostics
        if (!(GlobalConfig.HideUIFlags & HIDEUI_FLAG_HWTEST)) {
            UseSysAPFS = FALSE;
            // DA-TAG: Investigate This
            //         Is SingleAPFS really needed?
            //         Play safe and add it for now.
            //         SingleAPFS is TRUE by default.
            //         Including when no APFS present.
            if (SingleAPFS) {
                if (GlobalConfig.SyncAPFS                    &&
                    Volume->FSType  == FS_TYPE_APFS          &&
                    Volume->VolRole == APFS_VOLUME_ROLE_PREBOOT
                ) {
                    for (i = 0; i < SystemVolumesCount; i++) {
                        if (GuidsAreEqual (
                                &(SystemVolumes[i]->PartGuid),
                                &(Volume->PartGuid)
                            )
                        ) {
                            UseSysAPFS = TRUE;
                            break;
                        }
                    } // for
                }
            }

            DiagVolume = (
                UseSysAPFS
            ) ? SystemVolumes[i] : Volume;

            if (FileExists (
                    DiagVolume->RootDir,
                    MACOSX_DIAGNOSTICS
                )
            ) {
                SubEntry = CopyLoaderEntry (Entry);
                if (SubEntry != NULL) {
                    MY_FREE_POOL(SubEntry->LoaderPath);

                    SubEntry->Volume = DiagVolume;
                    SubEntry->me.Title = StrDuplicate (
                        L"Run Apple Hardware Test"
                    );
                    SubEntry->LoaderPath = StrDuplicate (
                        MACOSX_DIAGNOSTICS
                    );
                    SubEntry->UseGraphicsMode = (
                        GlobalConfig.GraphicsFor & GRAPHICS_FOR_OSX
                    );

                    AddMenuEntry (SubScreen, (REFIT_MENU_ENTRY *) SubEntry);
                }
            }
        } // if !(GlobalConfig.HideUIFlags & HIDEUI_FLAG_HWTEST)
        BREAD_CRUMB(L"%a:  A2 - OSType M:- END", __func__);
    }
    else if (Entry->OSType == 'L') {   // Entries for Linux kernels with EFI stub loaders
        LOG_SEP(L"X");
        BREAD_CRUMB(L"%a:  A1 - OSType L:- START", __func__);
        File = ReadLinuxOptionsFile (
            Entry->LoaderPath, Volume
        );

        BREAD_CRUMB(L"%a:  2", __func__);
        if (File != NULL) {
            BREAD_CRUMB(L"%a:  2a 1", __func__);
            KernelVersion = FindNumbers (Entry->LoaderPath);

            BREAD_CRUMB(L"%a:  2a 2", __func__);
            TokenCount = ReadTokenLine (File, &TokenList);

            BREAD_CRUMB(L"%a:  2a 3", __func__);
            if (TokenCount > 1) {
                // First entry requires special processing as was initially set up with
                // a default title but correct options by InitializeSubScreen() earlier.
                BREAD_CRUMB(L"%a:  2a 3a 1", __func__);
                ReplaceSubstring (
                    &(TokenList[1]),
                    KERNEL_VERSION,
                    KernelVersion
                );

                BREAD_CRUMB(L"%a:  2a 3a 2", __func__);
                if (SubScreen->Entries    != NULL &&
                    SubScreen->Entries[0] != NULL
                ) {
                    BREAD_CRUMB(L"%a:  2a 3a 2a 1", __func__);
                    GetBaseEntry (
                        SubScreen, &SubScreen->Entries[0]->Title,
                        TokenList[0], FALSE
                    );
                    BREAD_CRUMB(L"%a:  2a 3a 2a 2", __func__);
                }
                BREAD_CRUMB(L"%a:  2a 3a 3", __func__);
            }

            BREAD_CRUMB(L"%a:  2a 3", __func__);
            FreeTokenLine (&TokenList, &TokenCount);

            BREAD_CRUMB(L"%a:  2a 4", __func__);
            InitrdName = FindInitrd (
                Entry->LoaderPath, Volume
            );

            BREAD_CRUMB(L"%a:  2a 5", __func__);
            i = 0;
            while (1) {
                i += 1;

                LOG_SEP(L"X");
                BREAD_CRUMB(L"%a:  2a 5a 0 - WHILE LOOP:- START", __func__);

                TokenCount = ReadTokenLine (File, &TokenList);
                BREAD_CRUMB(L"%a:  2a 5a 1", __func__);
                if (TokenCount < 1) {
                    BREAD_CRUMB(L"%a:  2a 5a 1a 0 - Break", __func__);
                    FreeTokenLine (&TokenList, &TokenCount);

                    break;
                }

                BREAD_CRUMB(L"%a:  2a 5a 1a 1", __func__);
                ReplaceSubstring (
                    &(TokenList[1]),
                    KERNEL_VERSION,
                    KernelVersion
                );

                BREAD_CRUMB(L"%a:  2a 5a 2", __func__);
                SubEntry = CopyLoaderEntry (Entry);

                BREAD_CRUMB(L"%a:  2a 5a 3", __func__);
                if (SubEntry != NULL) {
                    BREAD_CRUMB(L"%a:  2a 5a 3a 1", __func__);
                    GetBaseEntry (
                        SubScreen, &SubEntry->me.Title,
                        TokenList[0], (i == 1) ? TRUE : FALSE
                    );

                    BREAD_CRUMB(L"%a:  2a 5a 3a 2", __func__);
                    MY_FREE_POOL(SubEntry->LoadOptions);

                    BREAD_CRUMB(L"%a:  2a 5a 3a 3", __func__);
                    SubEntry->LoadOptions = AddInitrdToOptions (
                        TokenList[1], InitrdName
                    );

                    BREAD_CRUMB(L"%a:  2a 5a 3a 4", __func__);
                    SubEntry->UseGraphicsMode = (
                        GlobalConfig.GraphicsFor & GRAPHICS_FOR_LINUX
                    );

                    BREAD_CRUMB(L"%a:  2a 5a 3a 5", __func__);
                    AddMenuEntry (SubScreen, (REFIT_MENU_ENTRY *) SubEntry);
                }

                BREAD_CRUMB(L"%a:  2a 5a 4", __func__);
                FreeTokenLine (&TokenList, &TokenCount);

                BREAD_CRUMB(L"%a:  2a 5a 5 - WHILE LOOP:- END", __func__);
                LOG_SEP(L"X");
            } // while {Infinite}

            BREAD_CRUMB(L"%a:  2a 6", __func__);
            MY_FREE_POOL(KernelVersion);
            MY_FREE_POOL(InitrdName);
            MY_FREE_FILE(File);

            BREAD_CRUMB(L"%a:  2a 7", __func__);
            OptionsBase = NULL;
            if (SubScreen->Entries    != NULL &&
                SubScreen->Entries[0] != NULL
            ) {
                BREAD_CRUMB(L"%a:  2a 7a 1", __func__);
                OptionsBase = (
                    (LOADER_ENTRY *)SubScreen->Entries[0]
                )->LoadOptions;
                BREAD_CRUMB(L"%a:  2a 7a 2", __func__);
            }

            BREAD_CRUMB(L"%a:  2a 8", __func__);
            AddBaseSnapshots (
                Entry, SubScreen, OptionsBase
            );

            BREAD_CRUMB(L"%a:  2a 9", __func__);
        } // if File

        BREAD_CRUMB(L"%a:  A2 - OSType L:- END", __func__);
    }
    else if (Entry->OSType == 'E') {   // Entries for ELILO
        LOG_SEP(L"X");
        BREAD_CRUMB(L"%a:  A1 - OSType E:- START", __func__);
        SubEntry = CopyLoaderEntry (Entry);
        if (SubEntry != NULL) {
            SubEntry->me.Title        = StrDuplicate (L"Load Instance: ELILO in Interactive Mode");
            SubEntry->LoadOptions     = StrDuplicate (L"-p");
            SubEntry->UseGraphicsMode = GlobalConfig.GraphicsFor & GRAPHICS_FOR_ELILO;

            AddMenuEntry (SubScreen, (REFIT_MENU_ENTRY *) SubEntry);
        }

        SubEntry = CopyLoaderEntry (Entry);
        if (SubEntry != NULL) {
            SubEntry->me.Title        = StrDuplicate (L"Load Instance: Linux for a 17\" iMac or a 15\" MacBook Pro (*)");
            SubEntry->LoadOptions     = StrDuplicate (L"-d 0 i17");
            SubEntry->UseGraphicsMode = GlobalConfig.GraphicsFor & GRAPHICS_FOR_ELILO;

            AddMenuEntry (SubScreen, (REFIT_MENU_ENTRY *) SubEntry);
        }

        SubEntry = CopyLoaderEntry (Entry);
        if (SubEntry != NULL) {
            SubEntry->me.Title        = StrDuplicate (L"Load Instance: Linux for a 20\" iMac (*)");
            SubEntry->LoadOptions     = StrDuplicate (L"-d 0 i20");
            SubEntry->UseGraphicsMode = GlobalConfig.GraphicsFor & GRAPHICS_FOR_ELILO;

            AddMenuEntry (SubScreen, (REFIT_MENU_ENTRY *) SubEntry);
        }

        SubEntry = CopyLoaderEntry (Entry);
        if (SubEntry != NULL) {
            SubEntry->me.Title        = StrDuplicate (L"Load Instance: Linux for a Mac Mini (*)");
            SubEntry->LoadOptions     = StrDuplicate (L"-d 0 mini");
            SubEntry->UseGraphicsMode = GlobalConfig.GraphicsFor & GRAPHICS_FOR_ELILO;

            AddMenuEntry (SubScreen, (REFIT_MENU_ENTRY *) SubEntry);
        }

        AddMenuInfoLine (SubScreen, L"NOTE: This is an example",             FALSE);
        AddMenuInfoLine (SubScreen, L"Entries marked with (*) may not work", FALSE);

        BREAD_CRUMB(L"%a:  A2 - OSType E:- END", __func__);
    }
    else if (Entry->OSType == 'X') {   // Entries for xom.efi
        LOG_SEP(L"X");
        BREAD_CRUMB(L"%a:  A1 - OSType X:- START", __func__);
        // Skip built-in selection and by default, only boot from hard disk
        Entry->LoadOptions = L"-s -h";

        SubEntry = CopyLoaderEntry (Entry);
        if (SubEntry != NULL) {
            SubEntry->me.Title        = StrDuplicate (L"Load Instance: Windows on Hard Disk");
            SubEntry->LoadOptions     = StrDuplicate (L"-s -h");
            SubEntry->UseGraphicsMode = GlobalConfig.GraphicsFor & GRAPHICS_FOR_WINDOWS;

            AddMenuEntry (SubScreen, (REFIT_MENU_ENTRY *) SubEntry);
        }

        SubEntry = CopyLoaderEntry (Entry);
        if (SubEntry != NULL) {
            SubEntry->me.Title        = StrDuplicate (L"Load Instance: Windows on Optical Disc");
            SubEntry->LoadOptions     = StrDuplicate (L"-s -c");
            SubEntry->UseGraphicsMode = GlobalConfig.GraphicsFor & GRAPHICS_FOR_WINDOWS;

            AddMenuEntry (SubScreen, (REFIT_MENU_ENTRY *) SubEntry);
        }

        SubEntry = CopyLoaderEntry (Entry);
        if (SubEntry != NULL) {
            SubEntry->me.Title        = StrDuplicate (L"Load Instance: XOM in Text Mode");
            SubEntry->LoadOptions     = StrDuplicate (L"-v");
            SubEntry->UseGraphicsMode = GlobalConfig.GraphicsFor & GRAPHICS_FOR_WINDOWS;

            AddMenuEntry (SubScreen, (REFIT_MENU_ENTRY *) SubEntry);
        }
        BREAD_CRUMB(L"%a:  A2 - OSType X:- END", __func__);
    } // Entries for xom.efi

    BREAD_CRUMB(L"%a:  B", __func__);
    do {
        LOG_SEP(L"X");
        BREAD_CRUMB(L"%a:  B 1", __func__);
        if (GenerateReturn) {
            BREAD_CRUMB(L"%a:  B 1a 1", __func__);
            if (!GetMenuEntryReturn (&SubScreen)) {
                BREAD_CRUMB(L"%a:  B 1a 1a 1 - Resource Exhaustion!!", __func__);
                BREAD_CRUMB(L"%a:  B 1a 2a 1 - Resource Exhaustion!!", __func__);
                FreeMenuScreen (&SubScreen);
                BREAD_CRUMB(L"%a:  B 1a 2a 2 - Break", __func__);

                break;
            }
            BREAD_CRUMB(L"%a:  B 1a 3", __func__);
        }

        BREAD_CRUMB(L"%a:  B 2 - END", __func__);
        Entry->me.SubScreen = SubScreen;
    } while (0); // This 'loop' only runs once

    BREAD_CRUMB(L"%a:  A MAIN END - VOID", __func__);
    LOG_DECREMENT();
    LOG_SEP(L"X");
} // VOID GenerateSubScreen()

// Sets a few defaults for a loader entry -- mainly the icon,
// but also the OS type code and shortcut letter.
// For Linux EFI stub loaders, also sets kernel options
// that will (with luck) work fairly automatically.
VOID SetLoaderDefaults (
    IN LOADER_ENTRY *Entry,
    IN CHAR16       *LoaderPath,
    IN REFIT_VOLUME *Volume
) {
    UINTN            i;
    CHAR16          *Temp;
    CHAR16          *PathOnly;
    CHAR16          *NameClues;
    CHAR16          *OSIconName;
    CHAR16          *TmpIconName;
    CHAR16          *DisplayName;
    CHAR16          *NoExtension;
    CHAR16          *TargetName;      // Do *NOT* Free
    CHAR16          *VentoyName;
    BOOLEAN          GotFlag;
    BOOLEAN          MacFlag;
    BOOLEAN          GotUEFI;
    BOOLEAN          GetImage;
    BOOLEAN          VetVolIcon;
    BOOLEAN          FoundVentoy;
    BOOLEAN          MergeFsName;
    BOOLEAN          ThisIconName;


    #if REFIT_DEBUG > 0
    ALT_LOG(1, LOG_LINE_NORMAL, L"Set Loader Defaults");
    #endif

    LOG_SEP(L"X");
    LOG_INCREMENT();
    BREAD_CRUMB(L"%a:  1 - START", __func__);


    BREAD_CRUMB(L"%a:  2", __func__);
    if (LoaderPath == NULL) {
        BREAD_CRUMB(L"%a:  2a 1", __func__);
        NameClues = NULL;
        PathOnly  = NULL;
    }
    else {
        BREAD_CRUMB(L"%a:  2b 1", __func__);
        NameClues = Basename (LoaderPath);
        PathOnly  = FindPath (LoaderPath);

        BREAD_CRUMB(L"%a:  2b 2", __func__);
        if (Entry->OSType == 'L' &&
            IsStriStr (NameClues, L"grub")
        ) {
            BREAD_CRUMB(L"%a:  2b 2a 1", __func__);
            // Grub is Often Wrongly Set as linux
            Entry->OSType =  'G';
        }
        else {
            BREAD_CRUMB(L"%a:  2b 2b 1", __func__);
            if (Entry->OSType == 'M') {
                BREAD_CRUMB(L"%a:  2b 2b 1a 1", __func__);
                if (IsStriStr (
                    NameClues, L"opencore"
                )) {
                    BREAD_CRUMB(L"%a:  2b 2b 1a 1a 1", __func__);
                    // OpenCore is Often Wrongly Set as Mac OS
                    Entry->OSType =  'O';
                }
                else {
                    BREAD_CRUMB(L"%a:  2b 2b 1a 1b 1", __func__);
                    // Assume Mac OS is present
                    HasMacOS = TRUE;
                }
                BREAD_CRUMB(L"%a:  2b 2b 1a 2", __func__);
            }
            BREAD_CRUMB(L"%a:  2b 2b 2", __func__);
        }
        BREAD_CRUMB(L"%a:  2b 3", __func__);
    }

    BREAD_CRUMB(L"%a:  3", __func__);
    TargetName  =  NULL;
    OSIconName  =  NULL;
    FoundVentoy = FALSE;
    if (AllowGraphicsMode) {
        ThisIconName           = FALSE;
        VetVolIcon   = MacFlag = FALSE;
        GotFlag      = GotUEFI = FALSE;

        BREAD_CRUMB(L"%a:  3a 1", __func__);
        if (Volume->DiskKind == DISK_KIND_NET) {
            BREAD_CRUMB(L"%a:  3a 1a 1", __func__);
            MergeStrings (
                &NameClues,
                Entry->me.Title, L' '
            );
        }
        else {
            BREAD_CRUMB(L"%a:  3a 1b 0", __func__);
            if (Entry->me.Image == NULL) {
                BREAD_CRUMB(L"%a:  3a 1b 0a 1", __func__);
                LoadVolumeBadgeIcon (&Volume);
                BREAD_CRUMB(L"%a:  3a 1b 0a 2", __func__);
                if (Volume->VolBadgeImage != NULL) {
                    BREAD_CRUMB(L"%a:  3a 1b 0a 2a 1", __func__);
                    Entry->me.BadgeImage = egCopyImage (
                        Volume->VolBadgeImage
                    );
                    BREAD_CRUMB(L"%a:  3a 1b 0a 2a 2", __func__);
                }
                BREAD_CRUMB(L"%a:  3a 1b 0a 3", __func__);
            }

            BREAD_CRUMB(L"%a:  3a 1b 1", __func__);
            if (Entry->me.Image == NULL        &&
                GlobalConfig.HiddenIconsPrefer &&
                !GlobalConfig.HiddenIconsIgnore
            ) {
                BREAD_CRUMB(L"%a:  3a 1b 1a 1", __func__);
                if (Volume->VolIconImage == NULL) {
                    BREAD_CRUMB(L"%a:  3a 1b 1a 1a 1", __func__);
                    LoadVolumeIcon (Volume);
                    VetVolIcon = TRUE;
                    BREAD_CRUMB(L"%a:  3a 1b 1a 1a 2", __func__);
                }
                BREAD_CRUMB(L"%a:  3a 1b 1a 2", __func__);
                if (Volume->VolIconImage != NULL) {
                    // Use ".VolumeIcon" image icon for loader
                    // Takes precedence all over options
                    BREAD_CRUMB(L"%a:  3a 1b 1a 2a 1", __func__);
                    Entry->me.Image = egCopyImage (
                        Volume->VolIconImage
                    );
                    BREAD_CRUMB(L"%a:  3a 1b 1a 2a 2", __func__);
                }
                BREAD_CRUMB(L"%a:  3a 1b 1a 3", __func__);
            }

            BREAD_CRUMB(L"%a:  3a 1b 2", __func__);
            if (Entry->me.Image == NULL) {
                BREAD_CRUMB(L"%a:  3a 1b 2a 1", __func__);
                #if REFIT_DEBUG > 0
                if (!GlobalConfig.HiddenIconsIgnore &&
                    GlobalConfig.HiddenIconsPrefer
                ) {
                    ALT_LOG(1, LOG_LINE_NORMAL,
                        L"Could *NOT* Find '.VolumeIcon' Image"
                    );
                }
                #endif

                BREAD_CRUMB(L"%a:  3a 1b 2a 2", __func__);
                if (LoaderPath != NULL &&
                    IsStriStr (
                        LoaderPath,
                        L"System\\Library\\CoreServices"
                    )
                ) {
                    BREAD_CRUMB(L"%a:  3a 1b 2a 2a 1", __func__);
                    MacFlag = TRUE;
                }

                BREAD_CRUMB(L"%a:  3a 1b 2a 3", __func__);
                if (GlobalConfig.HelpIcon) {
                    BREAD_CRUMB(L"%a:  3a 1b 2a 3a 1", __func__);
                    #if REFIT_DEBUG > 0
                    ALT_LOG(1, LOG_THREE_STAR_MID,
                        L"Skip Icon Search in Loader Directory ... Config Setting *IS NOT* Active:- 'decline_help_icon'"
                    );
                    #endif
                }
                else {
                    BREAD_CRUMB(L"%a:  3a 1b 2a 3b 1", __func__);
                    NoExtension = (
                        NameClues != NULL
                    ) ? StripEfiExtension (NameClues) : NULL;

                    BREAD_CRUMB(L"%a:  3a 1b 2a 3b 2", __func__);
                    if (NoExtension != NULL) {
                        // Locate custom icon for loader
                        // Takes precedence over the "hints" in OSIconName variable
                        #if REFIT_DEBUG > 0
                        ALT_LOG(1, LOG_LINE_NORMAL,
                            L"Search for Icon in Bootloader Directory"
                        );
                        #endif

                        BREAD_CRUMB(L"%a:  3a 1b 2a 3b 2a 1", __func__);
                        Entry->me.Image = egLoadIconAnyType (
                            Volume->RootDir,
                            PathOnly, NoExtension,
                            GlobalConfig.IconSizes[ICON_SIZE_BIG]
                        );

                        BREAD_CRUMB(L"%a:  3a 1b 2a 3b 2a 2", __func__);
                        if (Entry->me.Image == NULL &&
                            !GlobalConfig.HiddenIconsIgnore
                        ) {
                            BREAD_CRUMB(L"%a:  3a 1b 2a 3b 2a 2a 1", __func__);
                            if (Volume->VolIconImage == NULL) {
                                BREAD_CRUMB(L"%a:  3a 1b 2a 3b 2a 2a 1a 1", __func__);
                                if (!VetVolIcon) {
                                    BREAD_CRUMB(L"%a:  3a 1b 2a 3b 2a 2a 1a 1a 1", __func__);
                                    LoadVolumeIcon (
                                        Volume
                                    );
                                }
                                BREAD_CRUMB(L"%a:  3a 1b 2a 3b 2a 2a 1a 2", __func__);
                            }

                            BREAD_CRUMB(L"%a:  3a 1b 2a 3b 2a 2a 2", __func__);
                            if (Volume->VolIconImage != NULL) {
                                // Use ".VolumeIcon" image icon for loader
                                // no other icon type in bootloader directory
                                BREAD_CRUMB(L"%a:  3a 1b 2a 3b 2a 2a 2a 1", __func__);
                                Entry->me.Image = egCopyImage (
                                    Volume->VolIconImage
                                );
                            }
                            BREAD_CRUMB(L"%a:  3a 1b 2a 3b 2a 2a 3", __func__);
                        }

                        MY_FREE_POOL(NoExtension);
                        BREAD_CRUMB(L"%a:  3a 1b 2a 3b 2a 3", __func__);
                    }  // if NoExtension != NULL
                    BREAD_CRUMB(L"%a:  3a 1b 2a 3b 3", __func__);
                } // if/else GlobalConfig.HelpIcon
                BREAD_CRUMB(L"%a:  3a 1b 2a 4", __func__);
            } // if Entry->me.Image == NULL

            // Begin creating icon "hints" from last part of loader dir path
            BREAD_CRUMB(L"%a:  3a 1b 3", __func__);
            if (Entry->me.Image != NULL) {
                BREAD_CRUMB(L"%a:  3a 1b 3a 1", __func__);
                GotFlag = TRUE;
            }
            else {
                #if REFIT_DEBUG > 0
                BREAD_CRUMB(L"%a:  3a 1b 3b 1", __func__);
                if (Entry->me.Image == NULL) {
                    ALT_LOG(1, LOG_LINE_NORMAL,
                        L"Create Icon Hint from Loader Path:- '%s'",
                        LoaderPath
                    );
                }
                #endif

                BREAD_CRUMB(L"%a:  3a 1b 3b 2", __func__);
                OSIconName = FindLastDirName (
                    LoaderPath
                );

                BREAD_CRUMB(L"%a:  3a 1b 3b 3", __func__);
                if (OSIconName != NULL                  &&
                    GlobalConfig.HelpIcon               &&
                    !MyStriCmp (OSIconName, L"BOOT")    &&
                    !MyStriCmp (OSIconName, L"CoreServices")
                ) {
                    BREAD_CRUMB(L"%a:  3a 1b 3b 3a 1", __func__);
                    ThisIconName = TRUE;
                }
                else {
                    BREAD_CRUMB(L"%a:  3a 1b 3b 3b 1", __func__);
                    ThisIconName = FALSE;
                    MY_FREE_POOL(OSIconName);
                }

                BREAD_CRUMB(L"%a:  3a 1b 3b 4", __func__);
                // Add every "word" in the filesystem and partition names, delimited by
                // spaces, dashes (-), underscores (_), or colons (:), to the list of
                // hints to be used in searching for OS icons.
                if (Volume->FsName != NULL &&
                    Volume->FsName[0] != L'\0'
                ) {
                    BREAD_CRUMB(L"%a:  3a 1b 3b 4a 1", __func__);
                    if (GlobalConfig.SyncAPFS              &&
                        FindSubStr (Volume->FsName, L"PreBoot")
                    ) {
                        BREAD_CRUMB(L"%a:  3a 1b 3b 4a 1a 1", __func__);
                        MergeFsName = FALSE;
                    }
                    else {
                        BREAD_CRUMB(L"%a:  3a 1b 3b 4a 1b 1", __func__);
                        MergeFsName = TRUE;
                    }

                    BREAD_CRUMB(L"%a:  3a 1b 3b 4a 2", __func__);
                    if (MergeFsName) {
                        BREAD_CRUMB(L"%a:  3a 1b 3b 4a 2a 1", __func__);
                        if (Entry->me.Image == NULL) {
                            BREAD_CRUMB(L"%a:  3a 1b 3b 4a 2a 1a 1", __func__);
                            i = 0;
                            while (GlobalConfig.HandleVentoy && !FoundVentoy) {
                                VentoyName = FindCommaDelimited (
                                    VENTOY_NAMES, i++
                                );
                                if (VentoyName == NULL) break;

                                BREAD_CRUMB(L"%a:  3a 1b 3b 4a 2a 1a 1a 1 - WHILE LOOP:- START ... Check for Ventoy Partition", __func__);
                                if (MyStrBegins (
                                    VentoyName, Volume->FsName
                                )) {
                                    BREAD_CRUMB(L"%a:  3a 1b 3b 4a 2a 1a 1a 1a 1 - Found ... Set Ventoy Icon", __func__);
                                    FoundVentoy = TRUE;
                                    TargetName  = L"ventoy";
                                }
                                MY_FREE_POOL(VentoyName);
                                BREAD_CRUMB(L"%a:  3a 1b 3b 4a 2a 1a 1a 2 - WHILE LOOP:- END", __func__);
                            } // while

                            BREAD_CRUMB(L"%a:  3a 1b 3b 4a 2a 1a 2", __func__);
                            if (TargetName == NULL) {
                                BREAD_CRUMB(L"%a:  3a 1b 3b 4a 2a 1a 2a 1", __func__);
                                if (GlobalConfig.HelpIcon &&
                                    (
                                        (
                                            GuidsAreEqual (
                                                &(Volume->PartTypeGuid),
                                                &GuidESP
                                            )
                                        ) || (
                                            MyStriCmp (Volume->FsName, L"EFI") ||
                                            MyStriCmp (Volume->FsName, L"ESP") ||
                                            MyStriCmp (Volume->FsName, L"EFI System Partition")
                                        )
                                    )
                                ) {
                                    BREAD_CRUMB(L"%a:  3a 1b 3b 4a 2a 1a 2a 1a 1", __func__);
                                    GotUEFI = TRUE;
                                }

                                BREAD_CRUMB(L"%a:  3a 1b 3b 4a 2a 1a 2a 2", __func__);
                                if (Volume->FsName != NULL) {
                                    BREAD_CRUMB(L"%a:  3a 1b 3b 4a 2a 1a 2a 2a 1", __func__);
                                    if (!MyStriCmp (
                                        Volume->FsName, L"EFI"
                                    ) && !MyStriCmp (
                                        Volume->FsName, L"ESP"
                                    ) && !MyStriCmp (
                                        Volume->FsName, L"EFI System Partition"
                                    )) {
                                        BREAD_CRUMB(L"%a:  3a 1b 3b 4a 2a 1a 2a 2a 1a 1", __func__);
                                        TargetName = Volume->FsName;
                                    }
                                    BREAD_CRUMB(L"%a:  3a 1b 3b 4a 2a 1a 2a 2a 2", __func__);
                                }
                                BREAD_CRUMB(L"%a:  3a 1b 3b 4a 2a 1a 2a 3", __func__);
                            } // if TargetName == NULL

                            BREAD_CRUMB(L"%a:  3a 1b 3b 4a 2a 1a 3", __func__);
                            #if REFIT_DEBUG > 0
                            if (TargetName != NULL) {
                                ALT_LOG(1, LOG_LINE_NORMAL,
                                    L"Merge Hints Based on Name of Filesystem:- '%s'",
                                    TargetName
                                );
                            }
                            #endif

                            BREAD_CRUMB(L"%a:  3a 1b 3b 4a 2a 1a 4", __func__);
                            if (FoundVentoy) {
                                BREAD_CRUMB(L"%a:  3a 1b 3b 4a 2a 1a 4a 1", __func__);
                                MY_FREE_POOL(OSIconName);
                                OSIconName = StrDuplicate (
                                    TargetName
                                );
                            }
                            else {
                                BREAD_CRUMB(L"%a:  3a 1b 3b 4a 2a 1a 4b 1", __func__);
                                if (GlobalConfig.HelpIcon) {
                                    BREAD_CRUMB(L"%a:  3a 1b 3b 4a 2a 1a 4b 1a 1", __func__);
                                    MergeUniqueItems (
                                        &OSIconName, TargetName, L','
                                    );
                                }

                                BREAD_CRUMB(L"%a:  3a 1b 3b 4a 2a 1a 4b 2", __func__);
                                MergeUniqueWords (
                                    &OSIconName, TargetName, L','
                                );

                                BREAD_CRUMB(L"%a:  3a 1b 3b 4a 2a 1a 4b 3", __func__);
                            }
                            BREAD_CRUMB(L"%a:  3a 1b 3b 4a 2a 1a 5", __func__);
                        } // if Entry->me.Image == NULL
                        BREAD_CRUMB(L"%a:  3a 1b 3b 4a 2a 2", __func__);
                    }
                    else {
                        BREAD_CRUMB(L"%a:  3a 1b 3b 4a 2b 1", __func__);
                        if (!FoundVentoy            &&
                            Volume->VolName != NULL &&
                            Volume->VolName[0] != L'\0'
                        ) {
                            BREAD_CRUMB(L"%a:  3a 1b 3b 4a 2b 1a 1", __func__);
                            DisplayName = NULL;
                            if (GlobalConfig.SyncAPFS                    &&
                                Volume->FSType  == FS_TYPE_APFS          &&
                                Volume->VolRole == APFS_VOLUME_ROLE_PREBOOT
                            ) {
                                BREAD_CRUMB(L"%a:  3a 1b 3b 4a 2b 1a 1a 1", __func__);
                                DisplayName = GetVolumeGroupName (
                                    Entry->LoaderPath, Volume
                                );
                                BREAD_CRUMB(L"%a:  3a 1b 3b 4a 2b 1a 1a 2", __func__);
                            }

                            BREAD_CRUMB(L"%a:  3a 1b 3b 4a 2b 1a 2", __func__);
                            if (Entry->me.Image == NULL) {
                                BREAD_CRUMB(L"%a:  3a 1b 3b 4a 2b 1a 2a 1", __func__);
                                TargetName = (
                                    DisplayName != NULL
                                ) ? DisplayName : Volume->VolName;

                                BREAD_CRUMB(L"%a:  3a 1b 3b 4a 2b 1a 2a 2", __func__);
                                i = 0;
                                while (GlobalConfig.HandleVentoy && !FoundVentoy) {
                                    VentoyName = FindCommaDelimited (
                                        VENTOY_NAMES, i++
                                    );
                                    if (VentoyName == NULL) break;

                                    BREAD_CRUMB(L"%a:  3a 1b 3b 4a 2b 1a 2a 2a 1 - WHILE LOOP:- START ... Check for Ventoy Volume", __func__);
                                    if (MyStrBegins (
                                        VentoyName, TargetName
                                    )) {
                                        BREAD_CRUMB(L"%a:  3a 1b 3b 4a 2b 1a 2a 2a 1a 1 - Found Ventoy Volume ... Set Ventoy Icon", __func__);
                                        FoundVentoy =      TRUE;
                                        TargetName  = L"ventoy";
                                    }
                                    MY_FREE_POOL(VentoyName);
                                    BREAD_CRUMB(L"%a:  3a 1b 3b 4a 2b 1a 2a 2a 2 - WHILE LOOP:- END", __func__);
                                } // while

                                BREAD_CRUMB(L"%a:  3a 1b 3b 4a 2b 1a 2a 3", __func__);
                                if (GlobalConfig.HelpIcon &&
                                    (
                                        (
                                            GuidsAreEqual (
                                                &(Volume->PartTypeGuid),
                                                &GuidESP
                                            )
                                        ) || (
                                            MyStriCmp (TargetName, L"EFI") ||
                                            MyStriCmp (TargetName, L"ESP") ||
                                            MyStriCmp (TargetName, L"EFI System Partition")
                                        )
                                    )
                                ) {
                                    BREAD_CRUMB(L"%a:  3a 1b 3b 4a 2b 1a 2a 3a 1", __func__);
                                    GotUEFI = TRUE;
                                }

                                #if REFIT_DEBUG > 0
                                if (TargetName != NULL) {
                                    ALT_LOG(1, LOG_LINE_NORMAL,
                                        L"Merge Hints Based on Name of Volume:- '%s'",
                                        TargetName
                                    );
                                }
                                #endif

                                BREAD_CRUMB(L"%a:  3a 1b 3b 4a 2b 1a 2a 4", __func__);
                                if (FoundVentoy) {
                                    BREAD_CRUMB(L"%a:  3a 1b 3b 4a 2b 1a 2a 4a 1", __func__);
                                    MY_FREE_POOL(OSIconName);
                                    OSIconName = StrDuplicate (
                                        TargetName
                                    );
                                }
                                else {
                                    BREAD_CRUMB(L"%a:  3a 1b 3b 4a 2b 1a 2a 4b 1", __func__);
                                    if (GlobalConfig.HelpIcon) {
                                        BREAD_CRUMB(L"%a:  3a 1b 3b 4a 2a 1a 4b 1a 1", __func__);
                                        MergeUniqueItems (
                                            &OSIconName, TargetName, L','
                                        );
                                    }

                                    BREAD_CRUMB(L"%a:  3a 1b 3b 4a 2b 1a 2a 4b 2", __func__);
                                    MergeUniqueWords (
                                        &OSIconName, TargetName, L','
                                    );

                                    BREAD_CRUMB(L"%a:  3a 1b 3b 4a 2b 1a 2a 4b 3", __func__);
                                }
                                BREAD_CRUMB(L"%a:  3a 1b 3b 4a 2b 1a 2a 5", __func__);
                            } // if Entry->me.Image == NULL
                            BREAD_CRUMB(L"%a:  3a 1b 3b 4a 2b 1a 3", __func__);
                            MY_FREE_POOL(DisplayName);
                        } // if Volume->VolName
                        BREAD_CRUMB(L"%a:  3a 1b 3b 4a 2b 2", __func__);
                    } // if/else MergeFsName
                    BREAD_CRUMB(L"%a:  3a 1b 3b 4a 3", __func__);
                } // if Volume->FsName

                BREAD_CRUMB(L"%a:  3a 1b 3b 5", __func__);
                if (!FoundVentoy             &&
                    Volume->PartName != NULL &&
                    Volume->PartName[0] != L'\0'
                ) {
                    BREAD_CRUMB(L"%a:  3a 1b 3b 5a 1", __func__);
                    TargetName = NULL;
                    if (Entry->me.Image == NULL) {
                        BREAD_CRUMB(L"%a:  3a 1b 3b 5a 1a 1", __func__);
                        i = 0;
                        while (GlobalConfig.HandleVentoy && !FoundVentoy) {
                            VentoyName = FindCommaDelimited (
                                VENTOY_NAMES, i++
                            );
                            if (VentoyName == NULL) break;

                            BREAD_CRUMB(L"%a:  3a 1b 3b 5a 1a 1a 1 - WHILE LOOP:- START ... Check for Ventoy Partition", __func__);
                            if (MyStrBegins (
                                VentoyName, Volume->PartName
                            )) {
                                BREAD_CRUMB(L"%a:  3a 1b 3b 5a 1a 1a 1a 1 - Found ... Set Ventoy Icon", __func__);
                                FoundVentoy = TRUE;
                                TargetName  = L"ventoy";
                            }
                            MY_FREE_POOL(VentoyName);
                            BREAD_CRUMB(L"%a:  3a 1b 3b 5a 1a 1a 2 - WHILE LOOP:- END", __func__);
                        } // while

                        BREAD_CRUMB(L"%a:  3a 1b 3b 5a 1a 2", __func__);
                        if (!FoundVentoy &&
                            !MyStriCmp (Volume->FsName, Volume->PartName)
                        ) {
                            BREAD_CRUMB(L"%a:  3a 1b 3b 5a 1a 2a 1", __func__);
                            if (GlobalConfig.HelpIcon &&
                                (
                                    (
                                        GuidsAreEqual (
                                            &(Volume->PartTypeGuid),
                                            &GuidESP
                                        )
                                    ) || (
                                        MyStriCmp (Volume->PartName, L"EFI") ||
                                        MyStriCmp (Volume->PartName, L"ESP") ||
                                        MyStriCmp (Volume->PartName, L"EFI System Partition")
                                    )
                                )
                            ) {
                                BREAD_CRUMB(L"%a:  3a 1b 3b 5a 1a 2a 1a 1", __func__);
                                GotUEFI = TRUE;
                            }

                            BREAD_CRUMB(L"%a:  3a 1b 3b 5a 1a 2a 2", __func__);
                            if (Volume->PartName != NULL &&
                                !MyStrStr (Volume->PartName, L"Untitled")
                            ) {
                                BREAD_CRUMB(L"%a:  3a 1b 3b 5a 1a 2a 2a 1", __func__);
                                if (!MyStriCmp (
                                    Volume->PartName, L"EFI"
                                ) && !MyStriCmp (
                                    Volume->PartName, L"ESP"
                                ) && !MyStriCmp (
                                    Volume->PartName, L"EFI System Partition"
                                )) {
                                    BREAD_CRUMB(L"%a:  3a 1b 3b 5a 1a 2a 2a 1a 1", __func__);
                                    TargetName = Volume->PartName;
                                }
                                BREAD_CRUMB(L"%a:  3a 1b 3b 5a 1a 2a 2a 2", __func__);
                            }

                            #if REFIT_DEBUG > 0
                            if (TargetName != NULL) {
                                ALT_LOG(1, LOG_LINE_NORMAL,
                                    L"Merge Hints Based on Name of Partition:- '%s'",
                                    TargetName
                                );
                            }
                            #endif

                            BREAD_CRUMB(L"%a:  3a 1b 3b 5a 1a 2a 3", __func__);
                            if (GlobalConfig.HelpIcon) {
                                BREAD_CRUMB(L"%a:  3a 1b 3b 5a 1a 2a 3a 1", __func__);
                                MergeUniqueItems (
                                    &OSIconName, TargetName, L','
                                );
                                BREAD_CRUMB(L"%a:  3a 1b 3b 5a 1a 2a 3a 2", __func__);
                            }
                            BREAD_CRUMB(L"%a:  3a 1b 3b 5a 1a 2a 4", __func__);
                            MergeUniqueWords (
                                &OSIconName, TargetName, L','
                            );
                            BREAD_CRUMB(L"%a:  3a 1b 3b 5a 1a 2a 5", __func__);
                        }
                        BREAD_CRUMB(L"%a:  3a 1b 3b 5a 1a 3", __func__);
                    }
                    BREAD_CRUMB(L"%a:  3a 1b 3b 5a 2", __func__);
                }
                BREAD_CRUMB(L"%a:  3a 1b 3b 6", __func__);
            } // if/else Entry->me.Image != NULL
            BREAD_CRUMB(L"%a:  3a 1b 4", __func__);
        } // if/else Volume->DiskKind == DISK_KIND_NET

        GetImage = (
            Entry->me.Image == NULL
        ) ? TRUE : FALSE;
        BREAD_CRUMB(L"%a:  3a 2", __func__);
    } // if AllowGraphicsMode

    BREAD_CRUMB(L"%a:  4", __func__);
    if (!AllowGraphicsMode) {
        BREAD_CRUMB(L"%a:  4a 1", __func__);
        GetImage = FALSE;
    }

    // Detect Specific Loaders
    BREAD_CRUMB(L"%a:  5", __func__);
    TmpIconName = NULL;
    if (!FoundVentoy) {
        BREAD_CRUMB(L"%a:  5a A", __func__);
        if (FindSubStr (
            LoaderPath, MACOSX_LOADER_PATH
        )) {
            BREAD_CRUMB(L"%a:  5a 1", __func__);
            if (FileExists (
                Volume->RootDir, L"EFI\\RefindPlus\\config.conf"
            ) || FileExists (
                Volume->RootDir, L"EFI\\RefindPlus\\refind.conf"
            ) || FileExists (
                Volume->RootDir, L"EFI\\refind\\config.conf"
            ) || FileExists (
                Volume->RootDir, L"EFI\\refind\\refind.conf"
            )) {
                BREAD_CRUMB(L"%a:  5a 1a 1", __func__);
                if (GetImage) {
                    MergeUniqueStrings (
                        &TmpIconName, L"refind", L','
                    );
                }

                BREAD_CRUMB(L"%a:  5a 1a 2", __func__);
                Entry->OSType =  'R';
            }
            else {
                BREAD_CRUMB(L"%a:  5a 1b 1", __func__);
                if (GetImage) {
                    MergeUniqueStrings (
                        &TmpIconName, L"mac", L','
                    );
                }

                BREAD_CRUMB(L"%a:  5a 1b 2", __func__);
                Entry->OSType =  'M';
                if (!Entry->UseGraphicsMode) {
                    Entry->UseGraphicsMode = (
                        GlobalConfig.GraphicsFor & GRAPHICS_FOR_OSX
                    );
                }
            }
            BREAD_CRUMB(L"%a:  5a 2", __func__);
        }
        else if (
            MyStriCmp (NameClues, L"bootmgfw.efi") ||
            MyStriCmp (NameClues, L"bootmgr.efi")  ||
            MyStriCmp (NameClues, L"cdboot.efi")   ||
            MyStriCmp (NameClues, L"bkpbootmgfw.efi")
        ) {
            BREAD_CRUMB(L"%a:  5b 1", __func__);
            if (GetImage) {
                MergeUniqueStrings (
                    &TmpIconName,
                    L"windows,win8,win",
                    L','
                );
            }

            BREAD_CRUMB(L"%a:  5b 2", __func__);
            Entry->OSType =  'W';
            if (!Entry->UseGraphicsMode) {
                Entry->UseGraphicsMode = (
                    GlobalConfig.GraphicsFor & GRAPHICS_FOR_WINDOWS
                );
            }
        }
        else if (IsStriStr (
            NameClues, L"grub"
        )) {
            BREAD_CRUMB(L"%a:  5c_a 1", __func__);
            if (GetImage) {
                MergeUniqueItems (
                    &TmpIconName, L"grub,linux", L','
                );
            }

            BREAD_CRUMB(L"%a:  5c_a 2", __func__);
            GotFlag       = TRUE;
            Entry->OSType =  'G';
            if (!Entry->UseGraphicsMode) {
                Entry->UseGraphicsMode = (
                    GlobalConfig.GraphicsFor & GRAPHICS_FOR_GRUB
                );
            }
        }
        else if (
            IsStriStr (NameClues, L"SystemD") ||
            IsStriStr (NameClues, L"gummiboot")
        ) {
            BREAD_CRUMB(L"%a:  5c_b 1", __func__);
            if (GetImage) {
                MergeUniqueItems (
                    &TmpIconName,
                    L"systemd,gummiboot,uefi,linux",
                    L','
                );
            }

            BREAD_CRUMB(L"%a:  5c_b 2", __func__);
            GotFlag       = TRUE;
            Entry->OSType =  'S';
            if (!Entry->UseGraphicsMode) {
                Entry->UseGraphicsMode = (
                    GlobalConfig.GraphicsFor & GRAPHICS_FOR_SYSTEMD
                );
            }
        }
        else if (
            IsListItemSubstringIn (NameClues, GlobalConfig.LinuxPrefixes)
        ) {
            BREAD_CRUMB(L"%a:  5d 1", __func__);
            if (Volume->DiskKind != DISK_KIND_NET) {
                BREAD_CRUMB(L"%a:  5d 1a 1", __func__);
                GuessLinuxDistribution (
                    &TmpIconName, Volume,
                    LoaderPath, FALSE
                );

                BREAD_CRUMB(L"%a:  5d 1a 2", __func__);
                Entry->LoadOptions = GetMainLinuxOptions (
                    LoaderPath, Volume
                );
            }

            BREAD_CRUMB(L"%a:  5d 2", __func__);
            if (GetImage) {
                BREAD_CRUMB(L"%a:  5d 2a 1", __func__);
                Temp = StrDuplicate (L"linux");
                if (!GlobalConfig.HelpIcon) {
                    BREAD_CRUMB(L"%a:  5d 2a 1a 1", __func__);
                    MergeUniqueItems (
                        &TmpIconName, Temp, L','
                    );
                    MY_FREE_POOL(Temp);
                    BREAD_CRUMB(L"%a:  5d 2a 1a 2", __func__);
                }
                else {
                    BREAD_CRUMB(L"%a:  5d 2a 1b 1", __func__);
                    MergeUniqueItems (
                        &Temp, TmpIconName, ','
                    );
                    MY_FREE_POOL(TmpIconName);
                    TmpIconName = StrDuplicate (Temp);
                    BREAD_CRUMB(L"%a:  5d 2a 1b 2", __func__);
                }
                MY_FREE_POOL(Temp);
                BREAD_CRUMB(L"%a:  5d 2a 2", __func__);
            }

            BREAD_CRUMB(L"%a:  5d 3", __func__);
            GotFlag = TRUE;
            Entry->OSType =  'L';
            if (!Entry->UseGraphicsMode) {
                Entry->UseGraphicsMode = (
                    GlobalConfig.GraphicsFor & GRAPHICS_FOR_LINUX
                );
            }
        }
        else if (MyStriCmp (
            NameClues, L"opencore.efi"
        )) {
            BREAD_CRUMB(L"%a:  5e 1", __func__);
            if (GetImage) {
                MergeUniqueStrings (
                    &TmpIconName, L"opencore", L','
                );
            }

            BREAD_CRUMB(L"%a:  5e 2", __func__);
            GotFlag = TRUE;
            Entry->OSType =  'O';
            if (!Entry->UseGraphicsMode) {
                Entry->UseGraphicsMode = (
                    GlobalConfig.GraphicsFor & GRAPHICS_FOR_OPENCORE
                );
            }
        }
        else if (MyStriCmp (
            NameClues, L"clover.efi"
        )) {
            BREAD_CRUMB(L"%a:  5f 1", __func__);
            if (GetImage) {
                MergeUniqueStrings (
                    &TmpIconName, L"clover", L','
                );
            }

            BREAD_CRUMB(L"%a:  5f 2", __func__);
            GotFlag = TRUE;
            Entry->OSType =  'C';
            if (!Entry->UseGraphicsMode) {
                Entry->UseGraphicsMode = (
                    GlobalConfig.GraphicsFor & GRAPHICS_FOR_CLOVER
                );
            }
        }
        else if (IsStriStr (
            LoaderPath, L"\\refindplus\\"
        )) {
            BREAD_CRUMB(L"%a:  5g 1", __func__);
            if (GetImage) {
                MergeUniqueItems (
                    &TmpIconName,
                    L"refindplus,refind,refit",
                    L','
                );
            }

            BREAD_CRUMB(L"%a:  5g 2", __func__);
            GotFlag       = TRUE;
            Entry->OSType =  'R';
        }
        else if (IsStriStr (
            LoaderPath, L"\\refind\\"
        )) {
            BREAD_CRUMB(L"%a:  5h 1 - A", __func__);
            if (GetImage) {
                MergeUniqueItems (
                    &TmpIconName,
                    L"refind,refit,refindplus",
                    L','
                );
            }

            BREAD_CRUMB(L"%a:  5h 2 - A", __func__);
            GotFlag       = TRUE;
            Entry->OSType =  'R';
        }
        else if (IsStriStr (
            LoaderPath, L"\\refit\\"
        )) {
            BREAD_CRUMB(L"%a:  5i 1 - B", __func__);
            if (GetImage) {
                MergeUniqueStrings (
                    &TmpIconName,
                    L"refit,refind,refindplus",
                    L','
                );
            }

            BREAD_CRUMB(L"%a:  5i 2 - B", __func__);
            GotFlag       = TRUE;
            Entry->OSType =  'R';
        }
        else if (IsStriStr (LoaderPath, L"\\OpenBSD\\")) {
            BREAD_CRUMB(L"%a:  5i_obsd 1", __func__);
            if (GetImage) {
                MergeUniqueStrings (
                    &TmpIconName, L"openbsd,bsd", L','
                );
            }

            BREAD_CRUMB(L"%a:  5i_obsd 2", __func__);
            GotFlag       = TRUE;
            Entry->OSType =  'B';
        }
        else if (IsStriStr (LoaderPath, L"\\FreeBSD\\")) {
            BREAD_CRUMB(L"%a:  5i_fbsd 1", __func__);
            if (GetImage) {
                MergeUniqueStrings (
                    &TmpIconName, L"freebsd,bsd", L','
                );
            }

            BREAD_CRUMB(L"%a:  5i_fbsd 2", __func__);
            GotFlag       = TRUE;
            Entry->OSType =  'B';
        }
        else if (IsStriStr (LoaderPath, L"\\DragonFly\\")) {
            BREAD_CRUMB(L"%a:  5i_dfly 1", __func__);
            if (GetImage) {
                MergeUniqueStrings (
                    &TmpIconName, L"dragonflybsd,bsd", L','
                );
            }

            BREAD_CRUMB(L"%a:  5i_dfly 2", __func__);
            GotFlag       = TRUE;
            Entry->OSType =  'B';
        }
        else if (IsStriStr (LoaderPath, L"\\NetBSD\\")) {
            BREAD_CRUMB(L"%a:  5i_nbsd 1", __func__);
            if (GetImage) {
                MergeUniqueStrings (
                    &TmpIconName, L"netbsd,bsd", L','
                );
            }

            BREAD_CRUMB(L"%a:  5i_nbsd 2", __func__);
            GotFlag       = TRUE;
            Entry->OSType =  'B';
        }
        else if (IsStriStr (LoaderPath, L"\\Haiku\\")) {
            BREAD_CRUMB(L"%a:  5i_haik 1", __func__);
            if (GetImage) {
                MergeUniqueStrings (
                    &TmpIconName, L"haiku", L','
                );
            }

            BREAD_CRUMB(L"%a:  5i_haik 2", __func__);
            GotFlag       = TRUE;
            Entry->OSType =  'H';
        }
        else if (IsStriStr (
            LoaderPath, L"\\os2\\"
        )) {
            BREAD_CRUMB(L"%a:  5i_arca 1", __func__);
            if (GetImage) {
                MergeUniqueStrings (
                    &TmpIconName, L"os2,aos,arca,arcaos", L','
                );
            }

            BREAD_CRUMB(L"%a:  5i_arca 2", __func__);
            GotFlag       = TRUE;
            Entry->OSType =  '2';
        }
        else if (MyStriCmp (
            NameClues, L"diags.efi"
        )) {
            BREAD_CRUMB(L"%a:  5j 1", __func__);
            if (GetImage) {
                MergeUniqueStrings (
                    &TmpIconName, L"hwtest", L','
                );
            }
        }
        else if (MyStriCmp (
            NameClues, L"e.efi"
        ) || MyStriCmp (
            NameClues, L"elilo.efi"
        ) || IsStriStr (
            NameClues, L"elilo"
        )) {
            BREAD_CRUMB(L"%a:  5k 1", __func__);
            if (GetImage) {
                MergeUniqueItems (
                    &TmpIconName,
                    L"elilo,linux",
                    L','
                );
            }
            GotFlag       = TRUE;
            Entry->OSType =  'E';

            BREAD_CRUMB(L"%a:  5k 2", __func__);
            if (!Entry->UseGraphicsMode) {
                Entry->UseGraphicsMode = (
                    GlobalConfig.GraphicsFor & GRAPHICS_FOR_ELILO
                );
            }
        }
        else if (MyStriCmp (
            NameClues, L"xom.efi"
        )) {
            BREAD_CRUMB(L"%a:  5l 1", __func__);
            if (GetImage) {
                MergeUniqueItems (
                    &TmpIconName,
                    L"xom,windows,win,win8",
                    L','
                );
            }

            BREAD_CRUMB(L"%a:  5l 2", __func__);
            GotFlag       = TRUE;
            Entry->OSType =  'X';
            if (!Entry->UseGraphicsMode) {
                Entry->UseGraphicsMode = (
                    GlobalConfig.GraphicsFor & GRAPHICS_FOR_WINDOWS
                );
            }
        }
        else if (IsStriStr (
            NameClues, L"ipxe"
        )) {
            BREAD_CRUMB(L"%a:  5m 1", __func__);
            if (GetImage) {
                MergeUniqueStrings (
                    &TmpIconName, L"network", L','
                );
            }

            BREAD_CRUMB(L"%a:  5m 2", __func__);
            GotFlag       = TRUE;
            Entry->OSType =  'N';
        }
        BREAD_CRUMB(L"%a:  5a B", __func__);
    }

    BREAD_CRUMB(L"%a:  6", __func__);
    if (GetImage && TmpIconName != NULL) {
        BREAD_CRUMB(L"%a:  6a 1", __func__);
        if (!GlobalConfig.HelpIcon) {
            BREAD_CRUMB(L"%a:  6a 1a 1", __func__);
            MergeUniqueItems (
                &OSIconName, TmpIconName, L','
            );
            MY_FREE_POOL(TmpIconName);
        }
        else {
            BREAD_CRUMB(L"%a:  6a 1b 1", __func__);
            MergeUniqueItems (
                &TmpIconName, OSIconName, L','
            );
            MY_FREE_POOL(OSIconName);
            OSIconName = TmpIconName;
        }
        BREAD_CRUMB(L"%a:  6a 2", __func__);
    }

    BREAD_CRUMB(L"%a:  7", __func__);
    if (GetImage) {
        BREAD_CRUMB(L"%a:  7a 0", __func__);
        if (GotUEFI) {
            BREAD_CRUMB(L"%a:  7a 0a 1", __func__);
            TmpIconName = StrDuplicate (L"uefi");
            if (!GlobalConfig.HelpIcon || Entry->OSType != 0) {
                BREAD_CRUMB(L"%a:  7a 0a 1a 1", __func__);
                MergeUniqueItems (
                    &OSIconName, TmpIconName, L','
                );
                MY_FREE_POOL(TmpIconName);
                BREAD_CRUMB(L"%a:  7a 0a 1a 2", __func__);
            }
            else {
                BREAD_CRUMB(L"%a:  7a 0a 1b 1", __func__);
                MergeUniqueItems (
                    &TmpIconName, OSIconName, L','
                );
                MY_FREE_POOL(OSIconName);
                OSIconName = TmpIconName;
                BREAD_CRUMB(L"%a:  7a 0a 1b 2", __func__);
            }
            BREAD_CRUMB(L"%a:  7a 0a 2", __func__);
        }

        BREAD_CRUMB(L"%a:  7a 1", __func__);
        if (!GotFlag  &&
            !MacFlag  &&
            ThisIconName
        ) {
            BREAD_CRUMB(L"%a:  7a 1a 1", __func__);
            i = 0;
            while (!GotFlag) {
                Temp = FindCommaDelimited (
                    OSIconName, i++
                );
                if (Temp == NULL) break;

                LOG_SEP(L"X");
                BREAD_CRUMB(L"%a:  7a 1a 1a 1 - WHILE LOOP:- START", __func__);
                if (IsListItem (
                    Temp, BASE_LINUX_DISTROS
                )) {
                    GotFlag = TRUE;
                    TmpIconName = StrDuplicate (L"linux");
                    BREAD_CRUMB(L"%a:  7a 1a 1a 1a 1", __func__);
                    if (!GlobalConfig.HelpIcon) {
                        BREAD_CRUMB(L"%a:  7a 1a 1a 1a 1a 1", __func__);
                        MergeUniqueItems (
                            &OSIconName, TmpIconName, L','
                        );
                        MY_FREE_POOL(TmpIconName);
                        BREAD_CRUMB(L"%a:  7a 1a 1a 1a 1a 2", __func__);
                    }
                    else {
                        BREAD_CRUMB(L"%a:  7a 1a 1a 1a 1b 1", __func__);
                        MergeUniqueItems (
                            &TmpIconName, OSIconName, L','
                        );
                        MY_FREE_POOL(OSIconName);
                        OSIconName = TmpIconName;
                        BREAD_CRUMB(L"%a:  7a 1a 1a 1a 1b 2", __func__);
                    }
                    BREAD_CRUMB(L"%a:  7a 1a 1a 1a 2", __func__);
                }
                MY_FREE_POOL(Temp);

                BREAD_CRUMB(L"%a:  7a 1a 1a 2 - WHILE LOOP:- END", __func__);
                LOG_SEP(L"X");
            } // while
            BREAD_CRUMB(L"%a:  7a 1a 2", __func__);
        }

        BREAD_CRUMB(L"%a:  7a 2", __func__);
        ToLower (OSIconName);

        #if REFIT_DEBUG > 0
        ALT_LOG(1, LOG_LINE_NORMAL,
            L"Locate Icon Based on Hint String:- '%s'",
            (OSIconName != NULL) ? OSIconName : L"NULL"
        );
        #endif

        BREAD_CRUMB(L"%a:  7a 3", __func__);
        Entry->me.Image = LoadOSIcon (
            OSIconName, L"unknown",
            FALSE
        );
        BREAD_CRUMB(L"%a:  7a 4", __func__);
    } // if GetImage

    BREAD_CRUMB(L"%a:  8", __func__);
    if (Entry->OSType == 'L' ||
        Entry->OSType == 'E' ||
        Entry->OSType == 'G' ||
        Entry->OSType == 'S'
    ) {
        BREAD_CRUMB(L"%a:  8a 1", __func__);
        if (GlobalConfig.ToolLocationsExtra == NULL) {
            BREAD_CRUMB(L"%a:  8a 1a 1", __func__);
            GlobalConfig.ToolLocationsExtra = StrDuplicate (
                PathOnly
            );
            BREAD_CRUMB(L"%a:  8a 1a 2", __func__);
        }
        else {
            BREAD_CRUMB(L"%a:  8a 1b 1", __func__);
            MergeUniqueStrings (
                &GlobalConfig.ToolLocationsExtra, PathOnly, L','
            );
            BREAD_CRUMB(L"%a:  8a 1b 2", __func__);
        }
        BREAD_CRUMB(L"%a:  8a 2", __func__);
    }

    BREAD_CRUMB(L"%a:  9", __func__);
    MY_FREE_POOL(PathOnly);
    MY_FREE_POOL(OSIconName);
    MY_FREE_POOL(NameClues);

    BREAD_CRUMB(L"%a:  10 - END:- VOID", __func__);
    LOG_DECREMENT();
    LOG_SEP(L"X");
} // VOID SetLoaderDefaults()

CHAR16 * GetVolumeGroupName (
    IN CHAR16       *LoaderPath,
    IN REFIT_VOLUME *Volume
) {
    UINTN            i;
    UINTN            TestLen;
    UINTN            NameLen;
    UINTN            FlagLen;
    CHAR16          *TempStr;
    CHAR16          *DataTag;
    CHAR16          *VolumeGroupName;


    if (!GlobalConfig.SyncAPFS) {
        // Early Return
        return NULL;
    }

    VolumeGroupName = NULL;
    if (SingleAPFS) {
        for (i = 0; i < SystemVolumesCount; i++) {
            if (GuidsAreEqual (
                    &(SystemVolumes[i]->PartGuid),
                    &(Volume->PartGuid)
                )
            ) {
                VolumeGroupName = StrDuplicate (
                    SystemVolumes[i]->VolName
                );
                break;
            }
        } // for
    }

    if (VolumeGroupName == NULL) {
        for (i = 0; i < SystemVolumesCount; i++) {
            if (FindSubStr (
                    LoaderPath,
                    GuidAsString (
                        &(SystemVolumes[i]->VolUuid)
                    )
                )
            ) {
                VolumeGroupName = StrDuplicate (
                    SystemVolumes[i]->VolName
                );
                break;
            }
        } // for
    }

    if (VolumeGroupName == NULL) {
        for (i = 0; i < DataVolumesCount; i++) {
            if (FindSubStr (
                    LoaderPath,
                    GuidAsString (
                        &(DataVolumes[i]->VolUuid)
                    )
                )
            ) {
                // DA-TAG: Use 'DATA' volume name as last resort if required
                DataTag = L" - Data";
                TempStr = StrDuplicate (
                    DataVolumes[i]->VolName
                );
                if (FindSubStr (
                    TempStr, DataTag
                )) {
                    FlagLen = StrLen (DataTag);
                    NameLen = StrLen (TempStr);
                    if (NameLen > FlagLen) {
                        TestLen = NameLen - FlagLen;
                        TruncateString (
                            TempStr,
                            TestLen
                        );
                    }
                }

                VolumeGroupName = PoolPrint (
                    L"%s", TempStr
                );
                MY_FREE_POOL(TempStr);
                break;
            }
        } // for
    }

    return VolumeGroupName;
} // CHAR16 * GetVolumeGroupName()

// Add an NVRAM-based EFI boot loader entry to the menu.
static
LOADER_ENTRY * AddEfiLoaderEntry (
    IN EFI_DEVICE_PATH_PROTOCOL *EfiLoaderPath,
    IN CHAR16                   *LoaderTitle,
    IN UINT16                    EfiBootNum,
    IN UINTN                     Row,
    IN EG_IMAGE                 *Icon   OPTIONAL,
    IN UINTN                     TypeTag
) {
    CHAR16                      *TempStr;
    CHAR16                      *FullTitle;
    CHAR16                      *OSIconName;
    LOADER_ENTRY                *MenuEntry;


    MenuEntry = InitializeLoaderEntry (
        NULL
    );
    if (MenuEntry == NULL) {
        return NULL;
    }

    FullTitle = (
        LoaderTitle == NULL
    ) ? NULL : PoolPrint (
        L"Reboot to %s", LoaderTitle
    );

    MenuEntry->DiscoveryType = DISCOVERY_TYPE_AUTO;
    MenuEntry->me.Title      = StrDuplicate ((FullTitle   != NULL) ? FullTitle   : L"Instance: Unknown");
    MenuEntry->Title         = StrDuplicate ((LoaderTitle != NULL) ? LoaderTitle : L"Instance: Unknown");
    MenuEntry->EfiLoaderPath = DuplicateDevicePath (EfiLoaderPath);
    TempStr                  = DevicePathToStr (EfiLoaderPath);

    #if REFIT_DEBUG > 0
    if (TypeTag != TAG_SHELL) {
        ALT_LOG(1, LOG_LINE_NORMAL,
            L"Append uEFI Loader Entry:- '%s'",
            MenuEntry->Title
        );
        ALT_LOG(1, LOG_THREE_STAR_MID,
            L"uEFI Loader Path:- '%s'", TempStr
        );
    }
    #endif

    MY_FREE_POOL(TempStr);

    MenuEntry->EfiBootNum = EfiBootNum;

    OSIconName = NULL;
    MergeUniqueWords   (&OSIconName, MenuEntry->me.Title, L',');
    MergeUniqueStrings (&OSIconName, LABEL_UNKNOWN,       L',');

    MenuEntry->me.Image = (
        Icon != NULL
    ) ? egCopyImage (
        Icon
    ) : LoadOSIcon (
        OSIconName,
        NULL, FALSE
    );

    MenuEntry->me.BadgeImage = (
        Row != 0
    ) ? NULL : BuiltinIcon (
        BUILTIN_ICON_VOL_EFI
    );

    MY_FREE_POOL(OSIconName);

    MenuEntry->Volume      = NULL;
    MenuEntry->LoaderPath  = NULL;
    MenuEntry->LoadOptions = NULL;
    MenuEntry->InitrdPath  = NULL;
    MenuEntry->Enabled     = TRUE;


    switch (TypeTag) {
        case TAG_SHELL:
            // DA-TAG: 'me.Row' is an Instance ID for 'ShellEntryItems'.
            //         That is, a proxy and not the actual screen row.
            MenuEntry->me.Row = ShellEntryItemsCount;

            // DA-TAG: 'me.Tag' is a Type ID for 'ShellEntryItems'.
            //         That is, a proxy and not the actual Type ID.
            MenuEntry->me.Tag = TAG_BASE;
            AddListElement (
                (VOID ***) &ShellEntryItems,
                &ShellEntryItemsCount, MenuEntry
            );
        break;
        default:
            // DA-TAG: 'me.Row' is the actual row on 'MainMenu'
            MenuEntry->me.Row = Row;

            // DA-TAG: 'me.Row' is a Type ID for 'MainMenu'
            MenuEntry->me.Tag = TAG_FIRMWARE_LOADER;

            AddMenuEntry (
                MainMenu,
                (REFIT_MENU_ENTRY *) MenuEntry
            );
    } // switch

    return MenuEntry;
} // static LOADER_ENTRY * AddEfiLoaderEntry()

// Compares two EFI_TIME entities
//
// Returns:
//  -1 if T1  < T2
//   0 if T1 == T2
//   1 if T1 >  T2
static
INTN TimeComp (
    IN EFI_TIME *T1,
    IN EFI_TIME *T2
) {
    if (T1->Year   != T2->Year  ) return (T1->Year   > T2->Year  ) ? 1 : -1;
    if (T1->Month  != T2->Month ) return (T1->Month  > T2->Month ) ? 1 : -1;
    if (T1->Day    != T2->Day   ) return (T1->Day    > T2->Day   ) ? 1 : -1;
    if (T1->Hour   != T2->Hour  ) return (T1->Hour   > T2->Hour  ) ? 1 : -1;
    if (T1->Minute != T2->Minute) return (T1->Minute > T2->Minute) ? 1 : -1;
    if (T1->Second != T2->Second) return (T1->Second > T2->Second) ? 1 : -1;

    return 0;
} // static INTN TimeComp()

// Inserts NewEntry into LoaderList, maintaining descending order
// based on timestamp. Rescue kernels (vmlinuz-0-rescue) are always
// appended at the end to avoid being selected by default.
// The most recent entry will be at the head.
static struct
LOADER_LIST * AddLoaderListEntry (
    struct LOADER_LIST *LoaderList,
    struct LOADER_LIST *NewEntry
) {
    struct LOADER_LIST *LatestEntry;
    struct LOADER_LIST *CurrentEntry;
    struct LOADER_LIST *PrevEntry;
    BOOLEAN             StringHere;
    BOOLEAN             LinuxRescue;
    INTN                TimeDiffTest;


    if (LoaderList == NULL) {
        return NewEntry;
    }

    // Handle "rescue" kernels
    LinuxRescue = IsStriStr (
        NewEntry->FileName, L"vmlinuz-0-rescue"
    ) ? TRUE : FALSE;

    if (LinuxRescue) {
        // Append to end of list
        CurrentEntry = LoaderList;
        while (CurrentEntry->NextEntry != NULL) {
            CurrentEntry = CurrentEntry->NextEntry;
        }
        CurrentEntry->NextEntry = NewEntry;
        NewEntry->NextEntry = NULL;

        return LoaderList;
    }

    // Handle "non-rescue" kernels
    PrevEntry = NULL;
    LatestEntry = CurrentEntry = LoaderList;

    while (CurrentEntry != NULL) {
        // Ignore existing rescue kernels in list
        StringHere = IsStriStr (
            CurrentEntry->FileName,
            L"vmlinuz-0-rescue"
        );
        if (StringHere) {
            PrevEntry = CurrentEntry;
            CurrentEntry = CurrentEntry->NextEntry;

            continue;
        }

        TimeDiffTest = TimeComp (
            &(NewEntry->TimeStamp),
            &(CurrentEntry->TimeStamp)
        );
        if (TimeDiffTest >= 0) break;

        PrevEntry = CurrentEntry;
        CurrentEntry = CurrentEntry->NextEntry;
    } // while

    NewEntry->NextEntry = CurrentEntry;

    if (PrevEntry == NULL) {
        LatestEntry = NewEntry;
    }
    else {
        PrevEntry->NextEntry = NewEntry;
    }

    return LatestEntry;
} // static VOID AddLoaderListEntry()

// Delete the LOADER_LIST linked list
static
VOID CleanUpLoaderList (
    struct LOADER_LIST *LoaderList
) {
    struct LOADER_LIST *Temp;


    if (LoaderList == NULL) {
        return;
    }

    while (LoaderList != NULL) {
        Temp       = LoaderList;
        LoaderList = LoaderList->NextEntry;
        MY_FREE_POOL(Temp->FileName);
        MY_FREE_POOL(Temp);
    } // while
} // static VOID CleanUpLoaderList()

// Add a specified EFI boot loader to the list.
// Uses automatic settings for icons/options etc.
LOADER_ENTRY * AddLoaderEntry (
    IN OUT CHAR16       *LoaderPath,
    IN     CHAR16       *LoaderTitle,
    IN OUT REFIT_VOLUME *Volume,
    IN     BOOLEAN       SubScreenReturn,
    IN     BOOLEAN       CheckLinux
) {
    UINTN                i;
    CHAR16              *KernFile;
    CHAR16              *NameStore;
    CHAR16              *DisplayName;
    CHAR16              *SearchName;
    CHAR16              *LinuxName;
    CHAR16              *ShowName;      // Do *NOT* Free
    CHAR16              *TmpName;       // Do *NOT* Free
    CHAR16              *TagBLS;
    BOOLEAN              Found;
    BOOLEAN              IsStub;
    BOOLEAN              GotUKI;
    BOOLEAN              GotSysD;
    BOOLEAN              GotGrub;
    BOOLEAN              GotElilo;
    BOOLEAN              GotPreBoot;
    LOADER_ENTRY        *LoaderEntry;


    if (!VolumeScanAllowed (
            Volume, TRUE, FALSE
        )
    ) {
        return NULL;
    }

    LoaderEntry = InitializeLoaderEntry (NULL);
    if (LoaderEntry == NULL) {
        // Early Return
        return NULL;
    }

    CleanUpPathNameSlashes (LoaderPath);

    ShowName = NULL;

    if (LoaderTitle != NULL) {
        LoaderEntry->Title = StrDuplicate (
            (
                MyStriCmp (LoaderTitle, FALLBACK_BASENAME)
            ) ? L"UEFI Fallback File" : LoaderTitle
        );
    }
    else {
        Found = FALSE;
        if (CheckLinux) {
            GotElilo = FALSE;
            GotSysD  = FALSE;
            GotGrub  = FALSE;
            TagBLS = PoolPrint (L"%s\\", BLS2_PATH);
            GotUKI = IsStriStr (LoaderPath, TagBLS);
            MY_FREE_POOL(TagBLS);

            if (GotUKI) {
                LoaderEntry->OSType = 'L';
            }
            else {
                GotElilo = IsStriStr (LoaderPath, L"\\Elilo");
                if (GotElilo) {
                    LoaderEntry->OSType = 'E';
                }
                else {
                    GotGrub = IsStriStr (LoaderPath, L"\\Grub");
                    if (GotGrub) {
                        LoaderEntry->OSType = 'G';
                    }
                    else {
                        GotSysD = (
                            IsStriStr (LoaderPath, L"\\SystemD") ||
                            IsStriStr (LoaderPath, L"\\GummiBoot")
                        );
                        if (GotSysD) {
                            LoaderEntry->OSType = 'S';
                        }
                    }
                }
            }

            IsStub = FALSE;
            if (!GotGrub && !GotSysD && !GotElilo && !GotUKI) {
                i = 0;
                while (!IsStub) {
                    SearchName = FindCommaDelimited (
                        GlobalConfig.LinuxPrefixes, i++
                    );
                    if (SearchName == NULL) break;

                    if (FindSubStr (
                        LoaderPath, SearchName
                    )) {
                        IsStub = TRUE;
                        LoaderEntry->OSType  = 'L';
                    }
                    MY_FREE_POOL(SearchName);
                }
            }

            i = 0;
            while (!Found) {
                LinuxName = FindCommaDelimited (
                    MAIN_LINUX_DISTROS, i++
                );
                if (LinuxName == NULL) break;

                if (!IsStub) {
                    SearchName = PoolPrint (
                        L"\\%s", LinuxName
                    );
                    if (FindSubStr (
                        LoaderPath, SearchName
                    )) {
                        Found = TRUE;
                        ShowName = GetShowName (
                            LinuxName
                        );

                        if (Volume->OSIconName == NULL) {
                            Volume->OSIconName = StrDuplicate (ShowName);
                            ToLower (Volume->OSIconName);
                        }

                        LoaderEntry->Title = (
                            !GotGrub && !GotSysD && !GotElilo && !GotUKI
                        ) ? PoolPrint (
                            L"Instance: Linux - %s",
                            ShowName
                        )
                        : (GotGrub)
                            ? PoolPrint (
                                L"Instance: Linux via Grub - %s",
                                ShowName
                            )
                            : (GotSysD)
                                ? PoolPrint (
                                    L"Instance: Linux via SDBoot - %s",
                                    ShowName
                                )
                                : (GotUKI)
                                    ? PoolPrint (
                                        L"Instance: Linux via UKI - %s",
                                        ShowName
                                    )
                                    : PoolPrint (
                                        L"Instance: Linux via Elilo - %s",
                                        ShowName
                                    );
                        MY_FREE_POOL(ShowName);
                    } // if FindSubStr

                    MY_FREE_POOL(SearchName);
                } // if !IsStub

                KernFile = NULL;
                TmpName = L" *!@!* FIND BUG *!@!*"; // Find bug if this appears

                if (!Found) {
                    if (LoaderPath != NULL) {
                        MY_FREE_POOL(LinuxName);
                        GuessLinuxDistribution (
                            &LinuxName, Volume,
                            LoaderPath, TRUE
                        );
                    }

                    if (LinuxName != NULL) {
                        if (!GlobalConfig.FoldLinuxKernels) {
                            KernFile = Basename (
                                LoaderPath
                            );
                            if (!MyStrStr (
                                KernFile, L"."
                            )) {
                                TmpName = KernFile;
                            }
                            else {
                                NameStore = StripSetExtension (
                                    L".signed", KernFile
                                );

                                MY_FREE_POOL(KernFile);
                                KernFile = StripEfiExtension (
                                    NameStore
                                );

                                TmpName = StripSetExtension (
                                    L".signed", KernFile
                                );

                                MY_FREE_POOL(NameStore);
                                MY_FREE_POOL(KernFile);
                                KernFile = TmpName;
                            }

                            i = 0;
                            Found = FALSE; // Temporarily used tor while loop
                            while (!Found) {
                                SearchName = FindCommaDelimited (
                                    GlobalConfig.LinuxPrefixes, i++
                                );
                                if (SearchName == NULL) break;

                                NameStore = PoolPrint (L"%s-", SearchName);
                                if (MyStrBegins (
                                    NameStore, KernFile
                                )) {
                                    Found = TRUE; // To break loop

                                    TmpName = GetSubStrAfter (
                                        NameStore, KernFile
                                    );
                                    if (!MyStrStr (
                                        TmpName, L"-"
                                    )) {
                                        TmpName = KernFile;
                                    }

                                    // DA-TAG: Deliberate
                                    if (MyStrBegins (
                                        L"linux-", TmpName
                                    )) {
                                        MY_FREE_POOL(NameStore);
                                        NameStore = GetSubStrAfter (
                                            L"linux-", KernFile
                                        );
                                        if (MyStrStr (
                                            NameStore, L"-"
                                        )) {
                                            TmpName = NameStore;
                                        }

                                        // DA-TAG: Important!
                                        //         Deref to maintain TmpName
                                        //         Bypasses NameStore free below
                                        MY_SOFT_FREE(NameStore);
                                    }
                                }

                                MY_FREE_POOL(NameStore);
                                MY_FREE_POOL(SearchName);
                            } // while
                        } // if !GlobalConfig.FoldLinuxKernels

                        Found = TRUE;  // Final Actual Setting
                        ShowName = GetShowName (
                            LinuxName
                        );

                        if (Volume->OSIconName == NULL) {
                            Volume->OSIconName = StrDuplicate (ShowName);
                            ToLower (Volume->OSIconName);
                        }

                        LoaderEntry->Title = (IsStub)
                            ? (KernFile == NULL)
                                ? PoolPrint (
                                    L"Instance: Linux via Stub - %s",
                                    ShowName
                                )
                                : PoolPrint (
                                    L"Instance: Linux via Stub - %s ::: %s",
                                    ShowName, TmpName
                                )
                            : (!GotGrub && !GotSysD && !GotElilo && !GotUKI)
                                ? PoolPrint (
                                    L"Instance: Linux - %s",
                                    ShowName
                                )
                                : (GotGrub)
                                    ? PoolPrint (
                                        L"Instance: Linux via Grub - %s",
                                        ShowName
                                    )
                                    : (GotSysD)
                                        ? PoolPrint (
                                            L"Instance: Linux via SDBoot - %s",
                                            ShowName
                                        )
                                        : (GotUKI)
                                            ? PoolPrint (
                                                L"Instance: Linux via UKI - %s",
                                                ShowName
                                            )
                                            : PoolPrint (
                                                L"Instance: Linux via Elilo - %s",
                                                ShowName
                                            );
                        MY_FREE_POOL(ShowName);
                    } // if LinuxName != NULL
                } // if !Found

                MY_FREE_POOL(KernFile);
                MY_FREE_POOL(LinuxName);
                MY_FREE_POOL(SearchName);
            } // while
        } // if CheckLinux

        if (!Found) {
            if (LoaderEntry->OSType == 'L') {
                LoaderEntry->Title = PoolPrint (
                    L"Instance: Linux - %s",
                    LoaderPath
                );
            }
            else {
                NameStore = Basename (
                    LoaderPath
                );
                if (MyStriCmp (
                    FALLBACK_BASENAME, NameStore
                )) {
                    if (MyStriCmp (
                        FALLBACK_FULLNAME, LoaderPath
                    )) {
                        LoaderEntry->Title = StrDuplicate (
                            L"UEFI Fallback File"
                        );
                    }
                    else {
                        MY_FREE_POOL(NameStore);
                        NameStore = FindLastDirName (
                            LoaderPath
                        );

                        LoaderEntry->Title = PoolPrint (
                            L"'%s' ::: '%s'%s",
                            FALLBACK_BASENAME,
                            (NameStore != NULL) ? NameStore : LoaderPath,
                            (NameStore != NULL) ? L" Dir"   : L""
                        );
                    }
                }
                else if (
                    MyStriCmp (NameStore, L"bootmgfw.efi")
                ) {
                    LoaderEntry->OSType = 'W';
                    LoaderEntry->Title = PoolPrint (
                        L"Instance: Windows (UEFI) - %s",
                        LoaderPath
                    );
                }
                else if (
                    LoaderEntry->OSType == 'G' ||
                    IsStriStr (NameStore, L"Grub")
                ) {
                    LoaderEntry->OSType = 'G';
                    LoaderEntry->Title = PoolPrint (
                        L"Instance: Grub - %s",
                        LoaderPath
                    );
                }
                else if (
                    LoaderEntry->OSType == 'S' ||
                    IsStriStr (NameStore, L"SystemD")
                ) {
                    LoaderEntry->OSType = 'S';
                    LoaderEntry->Title = PoolPrint (
                        L"Instance: SDBoot - %s",
                        LoaderPath
                    );
                }
                else if (
                    LoaderEntry->OSType == 'O' ||
                    MyStriCmp (NameStore, L"OpenCore.efi")
                ) {
                    LoaderEntry->OSType = 'O';
                    LoaderEntry->Title = PoolPrint (
                        L"Instance: OpenCore - %s",
                        LoaderPath
                    );
                }
                else if (
                    LoaderEntry->OSType == 'C' ||
                    MyStriCmp (NameStore, L"Clover.efi")
                ) {
                    LoaderEntry->OSType = 'C';
                    LoaderEntry->Title = PoolPrint (
                        L"Instance: Clover - %s",
                        LoaderPath
                    );
                }
                else if (
                    LoaderEntry->OSType == '2' ||
                    IsStriStr (LoaderPath, L"\\os2\\")
                ) {
                    LoaderEntry->OSType = '2';
                    LoaderEntry->Title = PoolPrint (
                        L"Instance: ArcaOS - %s",
                        LoaderPath
                    );
                }
                else {
                    LoaderEntry->Title = StrDuplicate (
                        LoaderPath
                    );
                }
                MY_FREE_POOL(NameStore);
            }
        }
    } // if/else LoaderTitle

    DisplayName = NULL;

    // DA-TAG: Limit to TianoCore
    #ifdef __MAKEWITH_TIANO
    if (Volume->FSType == FS_TYPE_APFS && GlobalConfig.SyncAPFS) {
        if (Volume->VolRole == APFS_VOLUME_ROLE_PREBOOT) {
            DisplayName = GetVolumeGroupName (
                LoaderPath, Volume
            );
            if (DisplayName == NULL) {
                return NULL;
            }

            GotPreBoot = FindSubStr (
                DisplayName, L"PreBoot"
            );
            if (GotPreBoot) {
                MY_FREE_POOL(DisplayName);
            }
            else {
                GotPreBoot = FindSubStr (
                    DisplayName, L"PreBoot"
                );
                if (GotPreBoot) {
                    MY_FREE_POOL(DisplayName);
                }
                else {
                    if (!SingleAPFS &&
                        IsListItem (
                            DisplayName,
                            GlobalConfig.DontScanVolumes
                        )
                    ) {
                        MY_FREE_POOL(DisplayName);

                        // Early Return on PreBoot of Blocked APFS Volume
                        return NULL;
                    }

                    MY_FREE_POOL(Volume->VolName);
                    Volume->VolName = PoolPrint (
                        L"PreBoot - %s",
                        DisplayName
                    );
                }
            }
        }
    }
    #endif

    #if REFIT_DEBUG > 0
    if (DisplayName != NULL) {
        ALT_LOG(1, LOG_THREE_STAR_MID, L"Synced PreBoot:- '%s'", DisplayName);
    }
    ALT_LOG(1, LOG_LINE_NORMAL, L"Add Loader Entry:- '%s'", LoaderEntry->Title);
    ALT_LOG(1, LOG_LINE_NORMAL, L"uEFI Loader File:- '%s'", LoaderPath);
    #endif

    SetVolumeBadgeIcon (Volume);

    TmpName               = (DisplayName != NULL) ? DisplayName : Volume->VolName;
    LoaderEntry->me.Title = (DisplayName != NULL || Volume->VolName != NULL)
        ? PoolPrint (
            L"Load %s%s%s%s%s",
            LoaderEntry->Title,
            SetVolJoin (LoaderEntry->Title, TRUE                   ),
            SetVolKind (LoaderEntry->Title, TmpName, Volume->FSType),
            SetVolFlag (LoaderEntry->Title, TmpName                ),
            SetVolType (LoaderEntry->Title, TmpName, Volume->FSType)
        )
        : PoolPrint (
            L"Load %s",
            (LoaderTitle != NULL) ? LoaderTitle : LoaderPath
        );

    LoaderEntry->me.Row = 0;
    LoaderEntry->me.BadgeImage = egCopyImage (Volume->VolBadgeImage);
    LoaderEntry->DiscoveryType = DISCOVERY_TYPE_AUTO;
    LoaderEntry->LoaderPath = (
        LoaderPath != NULL && (LoaderPath[0] != L'\\')
    ) ? StrDuplicate (L"\\") : NULL;

    MergeUniqueStrings (
        &(LoaderEntry->LoaderPath),
        LoaderPath, 0
    );

    LoaderEntry->Volume = Volume;
    SetLoaderDefaults (
        LoaderEntry,
        LoaderPath,
        Volume
    );
    GenerateSubScreen (
        LoaderEntry,
        Volume,
        SubScreenReturn
    );
    AddMenuEntry (
        MainMenu, (REFIT_MENU_ENTRY *) LoaderEntry
    );

    #if REFIT_DEBUG > 0
    TmpName = (DisplayName != NULL)
        ? DisplayName
        : (
            Volume->VolName != NULL
        ) ? Volume->VolName : LoaderEntry->LoaderPath;
    LOG_MSG(
        "%s  - Found %s%s%s%s%s",
        OffsetNext,
        LoaderEntry->Title,
        SetVolJoin (LoaderEntry->Title, FALSE                  ),
        SetVolKind (LoaderEntry->Title, TmpName, Volume->FSType),
        SetVolFlag (LoaderEntry->Title, TmpName                ),
        SetVolType (LoaderEntry->Title, TmpName, Volume->FSType)
    );

    ALT_LOG(1, LOG_THREE_STAR_END,
        L"Successfully Created Menu Entry for %s",
        LoaderEntry->Title
    );
    #endif

    MY_FREE_POOL(DisplayName);

    return LoaderEntry;
} // LOADER_ENTRY * AddLoaderEntry()

CHAR16 * SetVolKind (
    IN CHAR16 *OurItem,
    IN CHAR16 *VolName,
    IN UINT32  VolFSType
) {
    CHAR16    *RetVal;


    // DA-TAG: Order of Appearance is Important
    //         Do not trivially change this
    if (0);
    else if (VolFSType == FS_TYPE_FAT32       ) RetVal = L""         ;
    else if (VolFSType == FS_TYPE_FAT16       ) RetVal = L""         ;
    else if (VolFSType == FS_TYPE_FAT12       ) RetVal = L""         ;
    else if (VolFSType == FS_TYPE_EXFAT       ) RetVal = L""         ;
    else if (MyStriCmp (VolName, L"EFI"      )) RetVal = L""         ;
    else if (MyStriCmp (VolName, L"ESP"      )) RetVal = L""         ;
    else if (IsStriStr (VolName, L"Volume"   )) RetVal = L""         ;
    else if (IsStriStr (VolName, L"Partition")) RetVal = L""         ;
    else if (IsStriStr (VolName, L"XBOOTLDR" )) RetVal = L""         ;
    else if (MyStrEnds (L"' Dir", OurItem    )) RetVal = L""         ;
    else if (IsStriStr (OurItem, L" via "    )) RetVal = L""         ;
    else if (IsStriStr (OurItem, L"Instance:")) RetVal = L"Volume:- ";
    else                                        RetVal = L""         ;

    return RetVal;
} // CHAR16 * SetVolKind()

CHAR16 * SetVolJoin (
    IN CHAR16  *OurItem,
    IN BOOLEAN  ForBoot
) {
    CHAR16     *RetVal;


    // DA-TAG: Order of Appearance is Important
    //         Do not trivially change this
    if (0);
    else if (IsStriStr (OurItem, L" Stanza:"   )) RetVal = L""      ;
    else if (IsStriStr (OurItem, L" via Stub"  )) RetVal = L" | "   ;
    else if (MyStrEnds (L"' Dir", OurItem      )) RetVal = L" on "  ;
    else if (IsStriStr (OurItem, L" via "      )) RetVal = L" on "  ;
    else if (MyStriCmp (OurItem, L"Legacy Boot")) RetVal = L" for " ;
    else if (ForBoot                            ) RetVal = L" from ";
    else                                          RetVal = L" on "  ;

    return RetVal;
} // CHAR16 * SetVolJoin()

CHAR16 * SetVolFlag (
    IN CHAR16 *OurItem,
    IN CHAR16 *VolName
) {
    CHAR16    *RetVal;


    if (MyStrStr (
        OurItem, L" Stanza:"
    )) {
        RetVal = L"";
    }
    else {
        RetVal = VolName;
    }

    return RetVal;
} // CHAR16 * SetVolFlag()

static
CHAR16 * SetVolTypeEx (
    IN CHAR16 *VolName
) {
    return (
        IsStriStr (VolName, L"Linux")
    ) ? L" Partition" : L" Linux Partition";
} // static CHAR16 * SetVolType()

CHAR16 * SetVolType (
    IN CHAR16 *OurItem OPTIONAL,
    IN CHAR16 *VolName,
    IN UINT32  VolFSType
) {
    CHAR16    *RetVal;


    // DA-TAG: Order of Appearance is Important
    //         Do not trivially change this
    if (0);
    else if (IsStriStr (OurItem, L" Stanza:" )) RetVal = L""                 ;
    else if (IsStriStr (VolName, L"Partition")) RetVal = L""                 ;
    else if (IsStriStr (VolName, L"Volume"   )) RetVal = L""                 ;
    else if (MyStriCmp (VolName, L"ESP"      )) RetVal = L""                 ;
    else if (MyStriCmp (VolName, L"EFI"      )) RetVal = L" System Partition";
    else if (IsStriStr (OurItem, L" via Stub")) {
        RetVal = SetVolTypeEx (VolName);
    }
    else if (IsStriStr (OurItem, L"Instance:")) RetVal = L"";
    else if (IsStriStr (OurItem, L"(Legacy"  )) RetVal = L"";
    else if (
        IsStriStr (OurItem, L"vmLinuz-") ||
        IsStriStr (OurItem, L"bzImage-") ||
        IsStriStr (OurItem, L"Kernel-" ) ||
        IsStriStr (OurItem, L"Image-"  ) ||
        IsStriStr (VolName, L"XBOOTLDR")
    ) {
        RetVal = SetVolTypeEx (VolName);
    }
    else if (MyStriCmp (OurItem, L"Legacy Boot")) RetVal = L" Partition";
    else if (MyStriCmp (VolName, L"BOOTCAMP"   )) RetVal = L" Partition";
    else if (VolFSType == FS_TYPE_FAT32         ) RetVal = L" Partition";
    else if (VolFSType == FS_TYPE_FAT16         ) RetVal = L" Partition";
    else if (VolFSType == FS_TYPE_FAT12         ) RetVal = L" Partition";
    else if (VolFSType == FS_TYPE_EXFAT         ) RetVal = L" Partition";
    else                                          RetVal = L""          ;

    return RetVal;
} // CHAR16 * SetVolType()

// Returns FALSE if the specified file/volume matches GlobalConfig.DontScanDirs
// or GlobalConfig.DontScanVolumes specification, or if Path points to a volume
// other than the one specified by Volume, or if the specified path is 'SelfDir',
// or if the volume has been otherwise flagged as being 'unreadable',
// Returns TRUE if none of these conditions is met -- that is, if the path is
// eligible for scanning.
BOOLEAN ShouldScan (
    REFIT_VOLUME *Volume,
    CHAR16       *Path
) {
    UINTN         i;
    CHAR16       *VolName;
    CHAR16       *PathCopy;
    CHAR16       *DontScanDir;
    CHAR16       *VentoyName;
    BOOLEAN       ScanIt;


    if (GlobalConfig.NvramProtect &&
        (
            MyStrBegins (L"EFI\\APPLE",   Path) ||
            MyStrBegins (L"\\EFI\\APPLE", Path)
        )
    ) {
        return FALSE;
    }

    if (Volume->DeviceHandle == SelfVolume->DeviceHandle &&
        MyStriCmp (Path, SelfDirPath)
    ) {
        return FALSE;
    }

    if (MyStrStr (
        Path, L"\\memtest"
    )) {
        return FALSE;
    }

    // Do *NOT* Check for Ventoy in 'VolumeScanAllowed'
    ScanIt = VolumeScanAllowed (Volume, FALSE, FALSE);
    if (!ScanIt) {
        // Check for Ventoy here
        if (GlobalConfig.HandleVentoy) {
            if (MyStriCmp (
                Path, L"EFI\\BOOT"
            ) && FileExists (
                Volume->RootDir, FALLBACK_FULLNAME
            )) {
                i = 0;
                while (!ScanIt) {
                    VentoyName = FindCommaDelimited (
                        VENTOY_NAMES, i++
                    );
                    if (VentoyName == NULL) break;

                    if (MyStrBegins (
                        VentoyName, Volume->FsName
                    ) || MyStrBegins (
                        VentoyName, Volume->VolName
                    ) || MyStrBegins (
                        VentoyName, Volume->PartName
                    )) {
                        ScanIt = TRUE;
                    }
                    MY_FREE_POOL(VentoyName);
                } // while
            }
        }

        // Return 'FALSE' or 'TRUE' if Ventoy found
        return ScanIt;
    }

    // Check if any explicit volume declaration in Path is *NOT* Volume
    VolName  = NULL;
    PathCopy = StrDuplicate (Path);
    if (SplitVolumeAndFilename (
        &PathCopy, &VolName
    )) {
        if (VolName) {
            if (!MyStriCmp (
                VolName, Volume->FsName
            ) && !MyStriCmp (
                VolName, Volume->PartName
            )) {
                ScanIt = FALSE;
            }
            MY_FREE_POOL(VolName);
        }
    }
    MY_FREE_POOL(PathCopy);

    if (!ScanIt) {
        return FALSE;
    }

    // See if Volume is in GlobalConfig.DontScanDirs.
    i = 0;
    while (1) {
        DontScanDir = FindCommaDelimited (
            GlobalConfig.DontScanDirs, i++
        );
        if (DontScanDir == NULL) break;

        SplitVolumeAndFilename (
            &DontScanDir,
            &VolName
        );
        CleanUpPathNameSlashes (
            DontScanDir
        );
        if (VolName == NULL) {
            if (MyStriCmp (
                DontScanDir, Path
            )) {
                ScanIt = FALSE;
            }
        }
        else {
            if (MyStriCmp (
                DontScanDir, Path
            ) && VolumeMatchesDescription (
                Volume, VolName
            )) {
                ScanIt = FALSE;
            }
        }

        MY_FREE_POOL(VolName);
        MY_FREE_POOL(DontScanDir);

        if (!ScanIt) break;
    } // while {Infinite}

    return ScanIt;
} // BOOLEAN ShouldScan()

// Returns TRUE if the file is byte-for-byte identical with the fallback file
// on the volume AND if the file is not itself the fallback file; returns
// FALSE if the file is not identical to the fallback file OR if the file
// IS the fallback file. Intended for use in excluding the fallback boot
// loader when it is a duplicate of another boot loader.
static
BOOLEAN DuplicatesFallback (
    IN REFIT_VOLUME *Volume,
    IN CHAR16       *FileName
) {
    EFI_STATUS       Status;
    EFI_FILE_HANDLE  FileHandle;
    EFI_FILE_HANDLE  FallbackHandle;
    EFI_FILE_INFO   *FileInfo;
    EFI_FILE_INFO   *FallbackInfo;
    CHAR8           *FileContents;
    CHAR8           *FallbackContents;
    UINTN            FileSize;
    UINTN            FallbackSize;
    BOOLEAN          AreIdentical;


    if (!FileExists (
        Volume->RootDir, FileName
    ) || !FileExists (
        Volume->RootDir, FALLBACK_FULLNAME
    )) {
        return FALSE;
    }

    CleanUpPathNameSlashes (FileName);

    if (MyStriCmp (
        FileName, FALLBACK_FULLNAME
    )) {
        // Identical filenames ... so not a duplicate
        return FALSE;
    }

    Status = REFIT_CALL_5_WRAPPER(
        Volume->RootDir->Open, Volume->RootDir,
        &FileHandle, FileName,
        RefitReadOnly, 0
    );
    if (EFI_ERROR(Status)) {
        return FALSE;
    }

    FileInfo = LibFileInfo (FileHandle);
    FileSize = FileInfo->FileSize;
    MY_FREE_POOL(FileInfo);

    Status = REFIT_CALL_5_WRAPPER(
        Volume->RootDir->Open, Volume->RootDir,
        &FallbackHandle, FALLBACK_FULLNAME,
        RefitReadOnly, 0
    );
    if (EFI_ERROR(Status)) {
        REFIT_CALL_1_WRAPPER(
            FileHandle->Close, FileHandle
        );
        return FALSE;
    }

    FallbackInfo = LibFileInfo (
        FallbackHandle
    );
    FallbackSize = FallbackInfo->FileSize;
    MY_FREE_POOL(FallbackInfo);

    AreIdentical = FALSE;
    if (FallbackSize == FileSize) {
        // Do full check as could be identical
        FileContents     = AllocatePool (FileSize);
        FallbackContents = AllocatePool (FallbackSize);
        if (FileContents != NULL && FallbackContents != NULL) {
            Status = REFIT_CALL_3_WRAPPER(
                FileHandle->Read, FileHandle,
                &FileSize, FileContents
            );
            if (!EFI_ERROR(Status)) {
                Status = REFIT_CALL_3_WRAPPER(
                    FallbackHandle->Read, FallbackHandle,
                    &FallbackSize, FallbackContents
                );
            }
            if (!EFI_ERROR(Status)) {
                AreIdentical = (
                    CompareMem (
                        FileContents,
                        FallbackContents,
                        FileSize
                    ) == 0
                );
            }
        }

        MY_FREE_POOL(FileContents);
        MY_FREE_POOL(FallbackContents);
    }

    // DA-TAG: Investigate This
    //         Some systems (e.g., DUET, some Macs with large displays)
    //         may apparently crash if the following calls are reversed.
    REFIT_CALL_1_WRAPPER(FileHandle->Close, FallbackHandle);
    REFIT_CALL_1_WRAPPER(FileHandle->Close, FileHandle);

    return AreIdentical;
} // BOOLEAN DuplicatesFallback()

// Returns FALSE if two measures of file size are identical for a single file,
// TRUE if not or if the file cannot be opened and the other measure is non-0.
//
// NB: Despite the function name, it is not an actual direct test of symbolic
// link status, since EFI does not officially support symlinks. It does seem
// to be a reliable indicator though. However, disk errors might cause a file
// to fail to open, which would return a false positive -- but as this function
// is used to exclude symbolic links from the list of boot loaders, that is fine
// (given that such boot loader files would not work anyway).
//
// NB: *FullName MUST be properly cleaned up (using 'CleanUpPathNameSlashes')
static
BOOLEAN IsSymbolicLink (
    REFIT_VOLUME    *Volume,
    CHAR16          *FullName,
    EFI_FILE_INFO   *DirEntry
) {
    EFI_FILE_HANDLE  FileHandle;
    EFI_FILE_INFO   *FileInfo;
    EFI_STATUS       Status;
    UINTN            FileSize2;


    FileSize2 = 0;
    Status = REFIT_CALL_5_WRAPPER(
        Volume->RootDir->Open, Volume->RootDir,
        &FileHandle, FullName,
        RefitReadOnly, 0
    );
    if (!EFI_ERROR(Status)) {
        FileInfo = LibFileInfo (
            FileHandle
        );
        if (FileInfo != NULL) {
            FileSize2 = FileInfo->FileSize;
        }
        MY_FREE_POOL(FileInfo);
    }

    return (DirEntry->FileSize != FileSize2);
} // BOOLEAN IsSymbolicLink()

// Scan an individual directory for EFI boot loader files and, if found,
// add them to the list. Exception: Ignores FALLBACK_FULLNAME, which is picked
// up in ScanEfiFiles(). Sorts the entries within the loader directory so that
// the most recent one appears first in the list.
// Returns TRUE if a duplicate for FALLBACK_FILENAME was found, FALSE if not.
static
BOOLEAN ScanLoaderDir (
    IN REFIT_VOLUME    *Volume,
    IN CHAR16          *Path,
    IN CHAR16          *Pattern,
    IN OUT BOOLEAN     *FlagLoad
) {
    #if REFIT_DEBUG > 0
    BOOLEAN             FoundFlag;
    BOOLEAN             CheckMute = FALSE;
    #endif

    EFI_STATUS          Status;
    REFIT_DIR_ITER      DirIter;
    EFI_FILE_INFO      *DirEntry;
    CHAR16             *Message;
    CHAR16             *FullName;
    struct LOADER_LIST *NewLoader;
    struct LOADER_LIST *LoaderList;
    LOADER_ENTRY       *FirstKernel;
    LOADER_ENTRY       *LatestEntry;
    BOOLEAN             CheckIter;
    BOOLEAN             ExitHere;
    BOOLEAN             IsLinux;
    BOOLEAN             InSelfPath;
    BOOLEAN             SelfPathFlag;
    BOOLEAN             ShouldScanThis;
    BOOLEAN             IsFallbackLoader;
    BOOLEAN             FallbackDuplicate;

    const CHAR16       *ShellStrStart = SHELL_STR_START;


    #if REFIT_DEBUG > 0
    MY_MUTELOGGER_SET;
    #endif
    ShouldScanThis = ShouldScan (
        Volume, Path
    );
    #if REFIT_DEBUG > 0
    MY_MUTELOGGER_OFF;
    #endif

    if (!ShouldScanThis) {
        return FALSE;
    }

    #if REFIT_DEBUG > 0
    LOG_SEP(L"X");
    LOG_INCREMENT();
    BREAD_CRUMB(L"%a:  1 - START", __func__);
    #endif

    InSelfPath = MyStriCmp (Path, SelfDirPath);
    SelfPathFlag = (
        !InSelfPath || SelfDirPath != NULL || Path != NULL ||
        (InSelfPath && Volume->DeviceHandle != SelfVolume->DeviceHandle)
    );

    BREAD_CRUMB(L"%a:  2", __func__);
    if (!SelfPathFlag) {
        BREAD_CRUMB(L"%a:  2a 1 - END:- Path Flagged ... return FALSE", __func__);
        LOG_DECREMENT();
        LOG_SEP(L"X");

        return FALSE;
    }

    #if REFIT_DEBUG > 0
    ALT_LOG(
        1, LOG_LINE_NORMAL,
        L"Scan for '%s' Files in Location:- '%s'",
        Pattern, Path
    );
    #endif

    FallbackDuplicate = FALSE;
    LoaderList = NULL;
    ExitHere = FALSE;

    BREAD_CRUMB(L"%a:  3 - Run DirIterOpen", __func__);
    // Look through contents of the directory
    DirIterOpen (Volume->RootDir, Path, &DirIter);

    BREAD_CRUMB(L"%a:  4", __func__);
    while (1) {
        BREAD_CRUMB(L"%a:  4a 0 - Run DirIterNext", __func__);
        CheckIter = DirIterNext (
            &DirIter, FILTER_FILE,
            Pattern, &DirEntry
        );
        if (!CheckIter) break;

        LOG_SEP(L"X");
        BREAD_CRUMB(L"%a:  4a 1 - WHILE LOOP:- START", __func__);
        do {
            //BREAD_CRUMB(L"%a:  4a 1a 1", __func__);
            FullName = StrDuplicate (Path);

            //BREAD_CRUMB(L"%a:  4a 1a 2", __func__);
            MergeStrings (&FullName, DirEntry->FileName, L'\\');

            //BREAD_CRUMB(L"%a:  4a 1a 3", __func__);
            CleanUpPathNameSlashes (FullName);

            //BREAD_CRUMB(L"%a:  4a 1a 4", __func__);
            if (!Volume->AllowSymlinks) {
                //BREAD_CRUMB(L"%a:  4a 1a 4a 1", __func__);
                if (IsSymbolicLink (
                    Volume, FullName, DirEntry
                )) {
                    BREAD_CRUMB(L"%a:  4a 1a 5a 1a 1 - Skip Symlink", __func__);
                    // Skip This Entry
                    break;
                }
            }

            //BREAD_CRUMB(L"%a:  4a 1a 6", __func__);
            IsFallbackLoader = MyStriCmp (
                DirEntry->FileName,
                FALLBACK_BASENAME
            );

            #if REFIT_DEBUG > 0
            MY_MUTELOGGER_SET;
            #endif
            ShouldScanThis = IsValidLoader (
                Volume->RootDir,
                FullName
            );
            #if REFIT_DEBUG > 0
            MY_MUTELOGGER_OFF;
            #endif

            // Handle MEMTEST_FILES below, not in 'SyncDontScanFiles'
            //BREAD_CRUMB(L"%a:  4a 1a 7", __func__);
            if (!ShouldScanThis                               ||
                DirEntry->FileName[0] == '.'                  ||
                MyStrStr   (Path, L"\\memtest")               ||
                IsListItem (Path, GlobalConfig.ToolLocations) ||
                (
                    IsFallbackLoader &&
                    MyStriCmp (Path, L"EFI\\BOOT")
                ) || (
                    !IsFallbackLoader &&
                    IsListItem (
                        DirEntry->FileName,
                        MEMTEST_FILES
                    )
                ) || (
                    IsListItem (
                        DirEntry->FileName,
                        GlobalConfig.DontScanFiles
                    )
                ) || (
                    FilenameIn (
                        Volume, Path,
                        DirEntry->FileName,
                        GlobalConfig.DontScanFiles
                    )
                ) || (
                    IsListMatch (
                        DirEntry->FileName,
                        SKIPNAME_PATTERNS
                    )
                ) || (
                    MyStrBegins (
                        (CHAR16 *) ShellStrStart,
                        DirEntry->FileName
                    )
                ) || (
                    // TRUE == "SameName" + ".efi.signed" file present
                    HasSignedCounterpart (
                        Volume, FullName
                    )
                )
            ) {
                BREAD_CRUMB(L"%a:  4a 1a 7a 1 - Skip Entry:- '%s'", __func__,
                    DirEntry->FileName
                );
                // Skip This Entry
                break;
            }

            //BREAD_CRUMB(L"%a:  4a 1a 8", __func__);
            NewLoader = AllocateZeroPool (
                sizeof (struct LOADER_LIST)
            );
            if (NewLoader == NULL) {
                BREAD_CRUMB(
                    L"%a:  4a 1a 8a 8a 1 - Resource Exhaustion!!", __func__
                );
                // Resource Exhaustion
                ExitHere = TRUE;
                break;
            }

            //BREAD_CRUMB(L"%a:  4a 1a 9", __func__);
            NewLoader->FileName  = StrDuplicate (FullName);
            NewLoader->TimeStamp = DirEntry->ModificationTime;
            NewLoader->NextEntry = NULL;

            //BREAD_CRUMB(L"%a:  4a 1a 10", __func__);
            LoaderList = AddLoaderListEntry (
                LoaderList,
                NewLoader
            );

            //BREAD_CRUMB(L"%a:  4a 1a 11", __func__);
            if (DuplicatesFallback (
                Volume, FullName
            )) {
                //BREAD_CRUMB(L"%a:  4a 1a 8a 11a 1", __func__);
                FallbackDuplicate = TRUE;
            }

            //BREAD_CRUMB(L"%a:  4a 1a 12", __func__);
            IsLinux = IsListItemSubstringIn (
                FullName, GlobalConfig.LinuxPrefixes
            );

            //BREAD_CRUMB(L"%a:  4a 1a 13", __func__);
            if (IsLinux) {
                //BREAD_CRUMB(L"%a:  4a 1a 13a 1", __func__);
                if (GlobalConfig.ToolLocationsExtra == NULL) {
                    //BREAD_CRUMB(L"%a:  4a 1a 13a 1a 1", __func__);
                    GlobalConfig.ToolLocationsExtra = StrDuplicate (
                        Path
                    );
                    //BREAD_CRUMB(L"%a:  4a 1a 13a 1a 2", __func__);
                }
                else {
                    //BREAD_CRUMB(L"%a:  4a 1a 13a 1b 1", __func__);
                    MergeUniqueStrings (
                        &GlobalConfig.ToolLocationsExtra, Path, L','
                    );
                    //BREAD_CRUMB(L"%a:  4a 1a 13a 1b 2", __func__);
                }
                //BREAD_CRUMB(L"%a:  4a 1a 13a 2", __func__);
            }
            //BREAD_CRUMB(L"%a:  4a 1a 14", __func__);
        } while (0); // This 'loop' only runs once

        //BREAD_CRUMB(L"%a:  4a 1a 15", __func__);
        MY_FREE_POOL(FullName);
        MY_FREE_POOL(DirEntry);

        BREAD_CRUMB(L"%a:  4a 2 - WHILE LOOP:- END", __func__);
        LOG_SEP(L"X");

        if (ExitHere) break;
    } // while {Infinite}

    BREAD_CRUMB(L"%a:  5", __func__);
    if (LoaderList == NULL) {
        #if REFIT_DEBUG > 0
        FoundFlag   =       FALSE;
        #endif
    }
    else {
        *FlagLoad   =       TRUE;
        IsLinux     =      FALSE;
        NewLoader   = LoaderList;
        FirstKernel =       NULL;

        #if REFIT_DEBUG > 0
        FoundFlag   =       TRUE;
        #endif

        LOG_SEP(L"X");
        BREAD_CRUMB(L"%a:  5a 1", __func__);
        while (NewLoader != NULL) {

            BREAD_CRUMB(L"%a:  5a 1a 1 - WHILE LOOP:- START", __func__);
            IsLinux = IsListItemSubstringIn (
                NewLoader->FileName,
                GlobalConfig.LinuxPrefixes
            );

            //BREAD_CRUMB(L"%a:  5a 1a 2", __func__);
            if (IsLinux                    &&
                FirstKernel != NULL        &&
                GlobalConfig.FoldLinuxKernels
            ) {
                //BREAD_CRUMB(L"%a:  5a 1a 2a 1", __func__);
                AddKernelToSubmenu (
                    FirstKernel,
                    NewLoader->FileName,
                    Volume
                );
            }
            else {
                //BREAD_CRUMB(L"%a:  5a 1a 2b 1", __func__);
                DisplayLoader = TRUE;
                LatestEntry = AddLoaderEntry (
                    NewLoader->FileName,
                    NULL, Volume,
                    !(IsLinux && GlobalConfig.FoldLinuxKernels),
                    TRUE
                );

                //BREAD_CRUMB(L"%a:  5a 1a 2b 2", __func__);
                if (IsLinux && FirstKernel == NULL) {
                    //BREAD_CRUMB(L"%a:  5a 1a 2b 2a 1", __func__);
                    FirstKernel = LatestEntry;
                }
            }
            //BREAD_CRUMB(L"%a:  5a 1a 3", __func__);
            NewLoader = NewLoader->NextEntry;

            BREAD_CRUMB(L"%a:  5a 1a 4 - WHILE LOOP:- END", __func__);
            LOG_SEP(L"X");
        } // while

        BREAD_CRUMB(L"%a:  5a 2", __func__);
        if (IsLinux             &&
            FirstKernel != NULL &&
            GlobalConfig.FoldLinuxKernels
        ) {
            //BREAD_CRUMB(L"%a:  5a 2a 1", __func__);
            GetMenuEntryReturn (
                &FirstKernel->me.SubScreen
            );
            BREAD_CRUMB(L"%a:  5a 2a 3", __func__);
        }

        BREAD_CRUMB(L"%a:  5a 3", __func__);
        CleanUpLoaderList (LoaderList);
    } // if LoaderList != NULL

    BREAD_CRUMB(L"%a:  6", __func__);
    Status = DirIterClose (&DirIter);

    // DA-TAG: Investigate This
    //         EFI_INVALID_PARAMETER really is an error that should be reported;
    //         but reports have been received from users that get this error occasionally
    //         but nothing wrong has been found or the problem reproduced. It is therefore
    //         being put down to buggy EFI implementations and that particular error igored.
    BREAD_CRUMB(L"%a:  7", __func__);
    if (EFI_ERROR(Status)            &&
        Status != EFI_NOT_FOUND      &&
        Status != EFI_INVALID_PARAMETER
    ) {
        //BREAD_CRUMB(L"%a:  7a 1", __func__);
        if (Path != NULL) {
            //BREAD_CRUMB(L"%a:  7a 1a 1", __func__);
            Message = PoolPrint (
                L"While Scanning the '%s' Directory on '%s'",
                Path, Volume->VolName
            );
        }
        else {
            //BREAD_CRUMB(L"%a:  7a 1b 1", __func__);
            Message = PoolPrint (
                L"While Scanning the Root Directory on '%s'",
                Volume->VolName
            );
        }

        //BREAD_CRUMB(L"%a:  7a 2", __func__);
        CheckError (Status, Message);

        //BREAD_CRUMB(L"%a:  7a 3", __func__);
        MY_FREE_POOL(Message);
    }

    BREAD_CRUMB(L"%a:  8 - END:- return BOOLEAN FallbackDuplicate = '%s'", __func__,
        (FallbackDuplicate) ? L"TRUE" : L"FALSE"
    );
    LOG_DECREMENT();
    LOG_SEP(L"X");

    #if REFIT_DEBUG > 0
    if (FoundFlag) {
        ALT_LOG(1, LOG_BLANK_LINE_SEP, L"X");
    }
    #endif

    return FallbackDuplicate;
} // static BOOLEAN ScanLoaderDir()

// Run the IPXE_DISCOVER_NAME program, which obtains the IP address
// of the boot server and the name of the boot file it delivers.
static
CHAR16 * RuniPXEDiscover (
    EFI_HANDLE                 Volume
) {
    EFI_STATUS                 Status;
    EFI_DEVICE_PATH_PROTOCOL  *FilePath;
    EFI_HANDLE                 iPXEHandle;
    CHAR16                    *boot_info;
    UINTN                      boot_info_size;


    FilePath = FileDevicePath (
        Volume,
        IPXE_DISCOVER_NAME
    );
    Status = REFIT_CALL_6_WRAPPER(
        gBS->LoadImage, FALSE,
        SelfImageHandle, FilePath,
        NULL, 0, &iPXEHandle
    );
    if (EFI_ERROR(Status)) {
        return NULL;
    }

    boot_info      = NULL;
    boot_info_size =    0;
    REFIT_CALL_3_WRAPPER(
        gBS->StartImage, iPXEHandle,
        &boot_info_size, &boot_info
    );

    return boot_info;
} // RuniPXEDiscover()

// Scan for network (PXE) boot servers. This function relies on the presence
// of the IPXE_NAME and IPXE_DISCOVER_NAME program files on the volume from
// which RefindPlus launched. Howver, the tools are not entirely reliable.
static
VOID ScanNetboot (VOID) {
    CHAR16        *Temp;
    CHAR16        *Location;
    REFIT_VOLUME  *NetVolume;


    #if REFIT_DEBUG > 0
    ALT_LOG(1, LOG_THREE_STAR_SEP, L"Netboot (IPXE) Options");
    #endif

    if (FileExists (
        SelfVolume->RootDir, IPXE_NAME
    ) && IsValidLoader (
        SelfVolume->RootDir, IPXE_NAME
    ) && FileExists (
        SelfVolume->RootDir, IPXE_DISCOVER_NAME
    ) && IsValidLoader (
        SelfVolume->RootDir, IPXE_DISCOVER_NAME
    )) {
        Location = RuniPXEDiscover (
            SelfVolume->DeviceHandle
        );
        if (Location != NULL &&
            FileExists (
                SelfVolume->RootDir,
                IPXE_NAME
            )
        ) {
            NetVolume = CopyVolume (
                SelfVolume
            );
            if (NetVolume != NULL) {
                NetVolume->DiskKind = DISK_KIND_NET;

                MY_FREE_IMAGE(NetVolume->VolBadgeImage);
                NetVolume->VolBadgeImage = BuiltinIcon (
                    BUILTIN_ICON_VOL_NET
                );

                MY_FREE_POOL(NetVolume->PartName);
                MY_FREE_POOL(NetVolume->VolName);
                MY_FREE_POOL(NetVolume->FsName);

                DisplayLoader = TRUE;
                Temp = StrDuplicate (IPXE_NAME);
                AddLoaderEntry (
                    Temp, Location,
                    NetVolume, TRUE, FALSE
                );
                MY_FREE_POOL(Temp);

                FreeVolume (
                    &NetVolume
                );
            }
        }
    }
} // VOID ScanNetboot()

// Adds *FullFileName as a Mac OS loader, if it exists.
// Returns TRUE if the fallback loader is NOT a duplicate of this one,
// FALSE if it IS a duplicate.
static
BOOLEAN ScanMacOsLoader (
    REFIT_VOLUME *Volume,
    CHAR16       *FullFileName
) {
    UINTN         i;
    CHAR16       *NameOS;
    CHAR16       *VolName;
    CHAR16       *PathName;
    CHAR16       *FileName;
    BOOLEAN       InstallerMac;
    BOOLEAN       AddThisEntry;
    BOOLEAN       CheckFallback;
    BOOLEAN       GotRefindPlus;


    GotRefindPlus =  InstallerMac = FALSE;
    CheckFallback =  AddThisEntry =  TRUE;
    PathName = FileName = VolName =  NULL;

    SplitPathName (
        FullFileName,
        &VolName, &PathName,
        &FileName
    );
    if (FileExists (
        Volume->RootDir, FullFileName
    ) && !FilenameIn (
        Volume, PathName,
        L"boot.efi", GlobalConfig.DontScanFiles
    )) {
        if (FileExists (
            Volume->RootDir, L"EFI\\refind\\config.conf"
        ) || FileExists (
            Volume->RootDir, L"EFI\\refind\\refind.conf"
        ) || FileExists (
            Volume->RootDir, L"EFI\\RefindPlus\\config.conf"
        ) || FileExists (
            Volume->RootDir, L"EFI\\RefindPlus\\refind.conf"
        )) {
            GotRefindPlus = TRUE;
        }
        else {
            HasMacOS = TRUE;
            InstallerMac = IsInstallerMac (Volume);
            if (GlobalConfig.SyncAPFS) {
                for (i = 0; i < SystemVolumesCount; i++) {
                    if (GuidsAreEqual (
                            &(SystemVolumes[i]->VolUuid),
                            &(Volume->VolUuid)
                        )
                    ) {
                        AddThisEntry = FALSE;
                        break;
                    }
                } // for
            }
        }

        if (AddThisEntry) {
            NameOS = (GotRefindPlus)
                ? L"Instance: RefindPlus"
                : (InstallerMac)
                    ? L"Instance: Mac OS Installer"
                    : L"Instance: Mac OS";

            DisplayLoader = TRUE;
            GotLoader = TRUE;
            AddLoaderEntry (
                FullFileName, NameOS,
                Volume, TRUE, FALSE
            );
        }

        if (DuplicatesFallback (
            Volume, FullFileName
        )) {
            CheckFallback = FALSE;
        }
    }

    MY_FREE_POOL(VolName);
    MY_FREE_POOL(PathName);
    MY_FREE_POOL(FileName);

    return CheckFallback;
} // static BOOLEAN ScanMacOsLoader()

static
VOID ScanEfiFiles (
    REFIT_VOLUME           *Volume
) {
    EFI_STATUS              Status;
    UINTN                   i;
    UINTN                   Length;
    CHAR16                 *Temp;
    CHAR16                 *TmpMsg;
    CHAR16                 *VolTag;        // Do *NOT* Free
    CHAR16                 *VolName;
    CHAR16                 *FileName;
    CHAR16                 *SelfPath;
    CHAR16                 *Directory;
    CHAR16                 *VentoyName;
    CHAR16                 *ScanTargets;
    BOOLEAN                 ScanFallback;
    BOOLEAN                 FoundBRBackup;
    BOOLEAN                 FoundVentoy;
    BOOLEAN                 CheckIter;
    BOOLEAN                 ShowEntry;
    EFI_FILE_INFO          *EfiDirEntry;
    REFIT_DIR_ITER          EfiDirIter;

    static CHAR16          *LoaderMatchPatterns = NULL;


    //LOG_SEP(L"X");
    //LOG_INCREMENT();
    //BREAD_CRUMB(L"%a:  1 - START", __func__);

    VolTag = (
        Volume->VolName != NULL
    ) ? Volume->VolName : L"** No Name **";

    if (MyStriCmp (
        VolTag, L"Whole Disk Volume"
    )) {
        // Early Return
        return;
    }

    i = 0;
    FoundVentoy = FALSE;
    while (GlobalConfig.HandleVentoy && !FoundVentoy) {
        VentoyName = FindCommaDelimited (
            VENTOY_NAMES, i++
        );
        if (VentoyName == NULL) break;

        if (MyStrBegins (
            VentoyName, VolTag
        ) || MyStrBegins (
            VentoyName, Volume->FsName
        ) || MyStrBegins (
            VentoyName, Volume->PartName
        )) {
            FoundVentoy = TRUE;
        }
        MY_FREE_POOL(VentoyName);
    } // while

    // Skip Volumes in 'DontScanVolumes' List
    // Unless this is a 'Ventoy Volume'
    if (!VolumeScanAllowed (
        Volume, TRUE, FALSE
    )) {
        //BREAD_CRUMB(L"%a:  1a 1", __func__);
        if (!FoundVentoy) {
            //BREAD_CRUMB(L"%a:  1a 2a 1 - END:- VOID ... Exit on 'DontScan' Volume", __func__);
            //LOG_DECREMENT();
            //LOG_SEP(L"X");

            // Early Return on 'DontScan' Volume
            return;
        }
    }

    ScanFallback = TRUE;
    GotLoader = FALSE;
    if (FoundVentoy) {
        //BREAD_CRUMB(L"%a:  1a - GOTO 'VentoyJump'", __func__);
        goto VentoyJump;
    }

    //BREAD_CRUMB(L"%a:  2", __func__);
    if (Volume->FSType == FS_TYPE_NTFS) {
        //BREAD_CRUMB(L"%a:  2a 1", __func__);
        if (AppleFirmware &&
            MyStrStr (VolTag, L"BOOTCAMP")
        ) {
            //BREAD_CRUMB(L"%a:  2a 1a 1 - END:- VOID ... Exit on Windows BootCamp Volume", __func__);
            //LOG_DECREMENT();
            //LOG_SEP(L"X");

            // Early Return on Windows BootCamp Volume
            return;
        }
    }

    //BREAD_CRUMB(L"%a:  3", __func__);
    if (Volume->FSType == FS_TYPE_APFS) {
        //BREAD_CRUMB(L"%a:  3a 1", __func__);
        if (GlobalConfig.SyncAPFS) {
            //BREAD_CRUMB(L"%a:  3a 1a 1", __func__);
            if (SingleAPFS &&
                (
                    Volume->VolRole == APFS_VOLUME_ROLE_SYSTEM  ||
                    Volume->VolRole == APFS_VOLUME_ROLE_PREBOOT ||
                    Volume->VolRole == APFS_VOLUME_ROLE_UNDEFINED
                )
            ) {
                //BREAD_CRUMB(L"%a:  3a 1a 1a 1", __func__);
                for (i = 0; i < SkipApfsVolumesCount; i++) {
                    //LOG_SEP(L"X");
                    //BREAD_CRUMB(L"%a:  3a 1a 1a 1a 1 - FOR LOOP:- START", __func__);
                    if (GuidsAreEqual (
                            &(SkipApfsVolumes[i]->PartGuid),
                            &(Volume->PartGuid)
                        )
                    ) {
                        //BREAD_CRUMB(L"%a:  3a 1a 1a 1a 1a 1 - FOR LOOP:- END VOID ... Exit on APFS Volume Skip", __func__);
                        //LOG_DECREMENT();
                        //LOG_SEP(L"X");

                        // Early Return on APFS Volume Skip
                        return;
                    }
                    //BREAD_CRUMB(L"%a:  3a 1a 1a 1a 2 - FOR LOOP:- END", __func__);
                    //LOG_SEP(L"X");
                } // for
                //BREAD_CRUMB(L"%a:  3a 1a 1a 2", __func__);
            }

            //BREAD_CRUMB(L"%a:  3a 1a 2", __func__);
            for (i = 0; i < SystemVolumesCount; i++) {
                //LOG_SEP(L"X");
                //BREAD_CRUMB(L"%a:  3a 1a 2a 1 - FOR LOOP:- START", __func__);
                if (GuidsAreEqual (
                        &(SystemVolumes[i]->VolUuid),
                        &(Volume->VolUuid)
                    )
                ) {
                    //BREAD_CRUMB(L"%a:  3a 1a 2a 1a 1 - FOR LOOP:- END VOID ... Exit on Remapped APFS System Volume", __func__);
                    //LOG_DECREMENT();
                    //LOG_SEP(L"X");

                    // Early Return on Remapped APFS System Volume
                    return;
                }
                //BREAD_CRUMB(L"%a:  3a 1a 2a 2 - FOR LOOP:- END", __func__);
                //LOG_SEP(L"X");
            } // for
            //BREAD_CRUMB(L"%a:  3a 1a 3", __func__);
        }
        //BREAD_CRUMB(L"%a:  3a 2", __func__);
    } // if Volume->FSType == FS_TYPE_APFS

    //BREAD_CRUMB(L"%a:  4", __func__);
    #if REFIT_DEBUG > 0
    ALT_LOG(1, LOG_LINE_THIN_SEP,
        L"Handle uEFI Loaders on Volume:- '%s'",
        VolTag
    );
    #endif

    //BREAD_CRUMB(L"%a:  5", __func__);
    if (LoaderMatchPatterns == NULL) {
        //BREAD_CRUMB(L"%a:  5a 1", __func__);
        LoaderMatchPatterns = StrDuplicate (
            LOADER_MATCH_PATTERNS
        );
        if (GlobalConfig.ScanAllLinux &&
            GlobalConfig.LinuxMatchPatterns != NULL
        ) {
            //BREAD_CRUMB(L"%a:  5a 1a 1", __func__);
            MergeUniqueStrings (
                &LoaderMatchPatterns,
                GlobalConfig.LinuxMatchPatterns, L','
            );
            //BREAD_CRUMB(L"%a:  5a 1a 2", __func__);
        }
        //BREAD_CRUMB(L"%a:  5a 2", __func__);
    }

    //BREAD_CRUMB(L"%a:  6", __func__);
    // Check for Mac OS boot loader
    if (Volume->FSType != FS_TYPE_NTFS &&
        ShouldScan (Volume, MACOSX_LOADER_DIR)
    ) {
        //BREAD_CRUMB(L"%a:  6a 1", __func__);
        FileName = StrDuplicate (MACOSX_LOADER_PATH);

        //BREAD_CRUMB(L"%a:  6a 2", __func__);
        ScanFallback &= ScanMacOsLoader (
            Volume, FileName
        );
        MY_FREE_POOL(FileName);

        //BREAD_CRUMB(L"%a:  6a 3", __func__);
        DirIterOpen (
            Volume->RootDir,
            L"\\", &EfiDirIter
        );

        //BREAD_CRUMB(L"%a:  6a 4", __func__);
        while (1) {
            //BREAD_CRUMB(L"%a:  6a 4a 0 - Run DirIterNext", __func__);
            CheckIter = DirIterNext (
                &EfiDirIter, FILTER_DIRS,
                NULL, &EfiDirEntry
            );
            if (!CheckIter) break;

            //LOG_SEP(L"X");
            //BREAD_CRUMB(L"%a:  6a 4a 1 - WHILE LOOP:- START", __func__);
            if (IsGuid (
                EfiDirEntry->FileName
            )) {
                //BREAD_CRUMB(L"%a:  6a 4a 1a 1", __func__);
                FileName = PoolPrint (
                    L"%s\\%s",
                    EfiDirEntry->FileName,
                    MACOSX_LOADER_PATH
                );

                //BREAD_CRUMB(L"%a:  6a 4a 1a 2", __func__);
                ScanFallback &= ScanMacOsLoader (
                    Volume, FileName
                );

                //BREAD_CRUMB(L"%a:  6a 4a 1a 3", __func__);
                MY_FREE_POOL(FileName);
                FileName = PoolPrint (
                    L"%s\\%s",
                    EfiDirEntry->FileName,
                    L"boot.efi"
                );

                //BREAD_CRUMB(L"%a:  6a 4a 1a 4", __func__);
                if (Volume->FSType != FS_TYPE_APFS) {
                    //BREAD_CRUMB(L"%a:  6a 4a 1a 4a 1", __func__);
                    if (!IsStriStr (
                        GlobalConfig.MacOSRecoveryFiles, FileName
                    )) {
                        //BREAD_CRUMB(L"%a:  6a 4a 1a 4a 1a 1", __func__);
                        MergeUniqueStrings (
                            &GlobalConfig.MacOSRecoveryFiles, FileName, L','
                        );
                    }
                    //BREAD_CRUMB(L"%a:  6a 4a 1a 4a 2", __func__);
                }
                MY_FREE_POOL(FileName);
                //BREAD_CRUMB(L"%a:  6a 4a 1a 5", __func__);
            }

            //BREAD_CRUMB(L"%a:  6a 4a 2", __func__);
            MY_FREE_POOL(EfiDirEntry);

            //BREAD_CRUMB(L"%a:  6a 4a 3 - WHILE LOOP:- END", __func__);
            //LOG_SEP(L"X");
        } // while {Infinite}

        //BREAD_CRUMB(L"%a:  6a 5", __func__);
        DirIterClose (&EfiDirIter);

        // Check for XOM
        //BREAD_CRUMB(L"%a:  6a 6", __func__);
        FileName = StrDuplicate (
            L"System\\Library\\CoreServices\\xom.efi"
        );

        //BREAD_CRUMB(L"%a:  6a 7", __func__);
        if (FileExists (
            Volume->RootDir, FileName
        ) && !FilenameIn (
            Volume, MACOSX_LOADER_DIR,
            L"xom.efi", GlobalConfig.DontScanFiles
        )) {
            //BREAD_CRUMB(L"%a:  6a 7a 1", __func__);
            DisplayLoader = TRUE;
            GotLoader = TRUE;
            AddLoaderEntry (
                FileName, L"Instance: Windows XP (XoM)",
                Volume, TRUE, FALSE
            );

            //BREAD_CRUMB(L"%a:  6a 7a 2", __func__);
            if (DuplicatesFallback (
                Volume, FileName
            )) {
                //BREAD_CRUMB(L"%a:  6a 7a 2a 1", __func__);
                ScanFallback = FALSE;
            }
            //BREAD_CRUMB(L"%a:  6a 7a 3", __func__);
        }
        MY_FREE_POOL(FileName);

        //BREAD_CRUMB(L"%a:  6a 8", __func__);
    } // if ShouldScan MACOSX_LOADER_DIR

    //BREAD_CRUMB(L"%a:  7", __func__);
    // Check for Microsoft boot loader/menu
    if (ShouldScan (
        Volume, L"EFI\\Microsoft\\Boot"
    )) {
        FoundBRBackup = FALSE;

        //BREAD_CRUMB(L"%a:  7a 1", __func__);
        FileName = StrDuplicate (
            L"EFI\\Microsoft\\Boot\\bkpbootmgfw.efi"
        );

        //BREAD_CRUMB(L"%a:  7a 2", __func__);
        if (FileExists (
            Volume->RootDir, FileName
        ) && !FilenameIn (
            Volume, L"EFI\\Microsoft\\Boot",
            L"bkpbootmgfw.efi", GlobalConfig.DontScanFiles
        )) {
            //BREAD_CRUMB(L"%a:  7a 2a 1", __func__);
            FoundBRBackup = DisplayLoader = TRUE;
            GotLoader = TRUE;

            // Add Repair Backup
            AddLoaderEntry (
                FileName, L"Instance: Windows (UEFI) | BRBackup",
                Volume, TRUE, FALSE
            );

            //BREAD_CRUMB(L"%a:  7a 2a 2", __func__);
            if (DuplicatesFallback (
                Volume, FileName
            )) {
                //BREAD_CRUMB(L"%a:  7a 2a 2a 1", __func__);
                ScanFallback = FALSE;
            }
            //BREAD_CRUMB(L"%a:  7a 2a 3", __func__);
        }
        MY_FREE_POOL(FileName);

        //BREAD_CRUMB(L"%a:  7a 3", __func__);
        FileName = StrDuplicate (
            L"EFI\\Microsoft\\Boot\\bootmgfw.efi"
        );
        if (FileExists (
            Volume->RootDir, FileName
        ) && !FilenameIn (
            Volume, L"EFI\\Microsoft\\Boot",
            L"bootmgfw.efi", GlobalConfig.DontScanFiles
        )) {
            DisplayLoader = TRUE;
            GotLoader = TRUE;
            TmpMsg = (FoundBRBackup)
                ? L"Instance: Windows (UEFI) | Possibly GRUB"
                : L"Instance: Windows (UEFI)";
            AddLoaderEntry (
                FileName, TmpMsg,
                Volume, TRUE, FALSE
            );

            if (DuplicatesFallback (
                Volume, FileName
            )) {
                ScanFallback = FALSE;
            }
        }
        MY_FREE_POOL(FileName);

        //BREAD_CRUMB(L"%a:  7a 4", __func__);
    } // if ShouldScan

    //BREAD_CRUMB(L"%a:  8", __func__);
    // Scan the root directory for EFI executables
    if (!GotLoader) {
        //BREAD_CRUMB(L"%a:  8a 1", __func__);
        if (ScanLoaderDir (
            Volume, L"\\",
            LoaderMatchPatterns, &GotLoader
        )) {
            //BREAD_CRUMB(L"%a:  8a 1a 1", __func__);
            ScanFallback = FALSE;
        }
        //BREAD_CRUMB(L"%a:  8a 2", __func__);
    }

    // Scan Subdirectories of the 'EFI' Directory
    //BREAD_CRUMB(L"%a:  9", __func__);
    DirIterOpen (
        Volume->RootDir,
        L"EFI", &EfiDirIter
    );

    //BREAD_CRUMB(L"%a:  10", __func__);
    while (1) {
        //BREAD_CRUMB(L"%a:  10a 0 - Run DirIterNext", __func__);
        CheckIter = DirIterNext (
            &EfiDirIter, FILTER_DIRS,
            NULL, &EfiDirEntry
        );
        if (!CheckIter) break;

        //LOG_SEP(L"X");
        //BREAD_CRUMB(L"%a:  10a 1 - WHILE LOOP:- START", __func__);
        do {
            //BREAD_CRUMB(L"%a:  10a 1a 1", __func__);
            if (EfiDirEntry->FileName[0] == '.'              ||
                MyStriCmp  (EfiDirEntry->FileName, L"Tools") ||
                MyStriCmp  (EfiDirEntry->FileName, L"Linux") ||
                MyStriCmp  (EfiDirEntry->FileName, L"Boot" )
            ) {
                //BREAD_CRUMB(L"%a:  10a 1a 1a 1", __func__);
                // Skip ... Not boot loader or scanned later
                // EFI/BOOT handled as "Also Scan" location
                break;
            }

            //BREAD_CRUMB(L"%a:  10a 1a 2", __func__);
            FileName = PoolPrint (
                L"EFI\\%s",
                EfiDirEntry->FileName
            );

            //BREAD_CRUMB(L"%a:  10a 1a 3", __func__);
            if (ScanLoaderDir (
                Volume, FileName,
                LoaderMatchPatterns, &GotLoader
            )) {
                //BREAD_CRUMB(L"%a:  10a 1a 3a 1", __func__);
                ScanFallback = FALSE;
            }
            MY_FREE_POOL(FileName);
            //BREAD_CRUMB(L"%a:  10a 1a 4", __func__);
        } while (0); // This 'loop' only runs once

        //BREAD_CRUMB(L"%a:  10a 2", __func__);
        MY_FREE_POOL(EfiDirEntry);

        //BREAD_CRUMB(L"%a:  10a 3 - WHILE LOOP:- END", __func__);
        //LOG_SEP(L"X");
    } // while {Infinite}

    //BREAD_CRUMB(L"%a:  11", __func__);
    Status = DirIterClose (&EfiDirIter);

    //BREAD_CRUMB(L"%a:  14", __func__);
    if (EFI_ERROR(Status)       &&
        Status != EFI_NOT_FOUND &&
        Status != EFI_INVALID_PARAMETER
    ) {
        //BREAD_CRUMB(L"%a:  12a 1", __func__);
        Temp = PoolPrint (
            L"While Scanning the EFI System Partition on '%s'",
            VolTag
        );
        //BREAD_CRUMB(L"%a:  12a 2", __func__);
        CheckError (Status, Temp);
        MY_FREE_POOL(Temp);
        //BREAD_CRUMB(L"%a:  12a 3", __func__);
    }

    // Scan for Unified Kernel Images as per BLS 'Type 2' Setups
    //BREAD_CRUMB(L"%a:  13", __func__);
    DirIterOpen (
        Volume->RootDir,
        BLS2_PATH, &EfiDirIter
    );

    //BREAD_CRUMB(L"%a:  14", __func__);
    while (1) {
        //BREAD_CRUMB(L"%a:  14a 0 - Run DirIterNext", __func__);
        CheckIter = DirIterNext (
            &EfiDirIter, FILTER_FILE,
            NULL, &EfiDirEntry
        );
        if (!CheckIter) break;

        //LOG_SEP(L"X");
        //BREAD_CRUMB(L"%a:  14a 1 - WHILE LOOP:- START", __func__);
        do {
            //BREAD_CRUMB(L"%a:  14a 1a 1", __func__);
            FileName = PoolPrint (
                L"%s\\%s", BLS2_PATH,
                EfiDirEntry->FileName
            );

            //BREAD_CRUMB(L"%a:  14a 1a 2", __func__);
            ShowEntry = TRUE;
            if (!MyStrEnds (
                L".efi", EfiDirEntry->FileName
            )) {
                //BREAD_CRUMB(L"%a:  14a 1a 2a 1", __func__);
                if (!MyStrEnds (
                    L".efi.signed", EfiDirEntry->FileName
                )) {
                    //BREAD_CRUMB(L"%a:  14a 1a 2a 1a 1", __func__);
                    // Skip ... Not Valid EFI File
                    ShowEntry = FALSE;
                }
                //BREAD_CRUMB(L"%a:  14a 1a 2a 2", __func__);
            }
            else {
                //BREAD_CRUMB(L"%a:  14a 1a 2b 1", __func__);
                if (HasSignedCounterpart (
                    Volume, FileName
                )) {
                    //BREAD_CRUMB(L"%a:  14a 1a 2b 1a 1", __func__);
                    // TRUE == "SameName" + ".efi.signed" file present
                    ShowEntry = FALSE;
                }
                //BREAD_CRUMB(L"%a:  14a 1a 2b 2", __func__);
            }

            //BREAD_CRUMB(L"%a:  14a 1a 3", __func__);
            if (ShowEntry) {
                //BREAD_CRUMB(L"%a:  14a 1a 3a 1", __func__);
                ScanFallback = FALSE;
                DisplayLoader = TRUE;
                GotLoader = TRUE;
                AddLoaderEntry (
                    FileName, NULL,
                    Volume, TRUE, TRUE
                );
                //BREAD_CRUMB(L"%a:  14a 1a 3a 2", __func__);
            }
            MY_FREE_POOL(FileName);
            //BREAD_CRUMB(L"%a:  14a 1a 4", __func__);
        } while (0); // This 'loop' only runs once

        //BREAD_CRUMB(L"%a:  14a 2", __func__);
        MY_FREE_POOL(EfiDirEntry);

        //BREAD_CRUMB(L"%a:  14a 3 - WHILE LOOP:- END", __func__);
        //LOG_SEP(L"X");
    } // while {Infinite}

    //BREAD_CRUMB(L"%a:  15", __func__);
    Status = DirIterClose (&EfiDirIter);

    //BREAD_CRUMB(L"%a:  16", __func__);
    if (EFI_ERROR(Status)       &&
        Status != EFI_NOT_FOUND &&
        Status != EFI_INVALID_PARAMETER
    ) {
        //BREAD_CRUMB(L"%a:  16a 1", __func__);
        Temp = PoolPrint (
            L"While Scanning for 'Type 2' BLS Setups on '%s'",
            VolTag
        );
        //BREAD_CRUMB(L"%a:  16a 2", __func__);
        CheckError (Status, Temp);
        MY_FREE_POOL(Temp);
        //BREAD_CRUMB(L"%a:  16a 3", __func__);
    }

    //BREAD_CRUMB(L"%a:  16", __func__);
    // Do not scan fallback if duplicate of RefindPlus on same volume.
    if (ScanFallback) {
        //BREAD_CRUMB(L"%a:  16a 1", __func__);
        SelfPath = DevicePathToStr (
            SelfLoadedImage->FilePath
        );

        //BREAD_CRUMB(L"%a:  16a 2", __func__);
        CleanUpPathNameSlashes (SelfPath);

        //BREAD_CRUMB(L"%a:  16a 3", __func__);
        if (Volume->DeviceHandle == SelfLoadedImage->DeviceHandle &&
            DuplicatesFallback (Volume, SelfPath)
        ) {
            //BREAD_CRUMB(L"%a:  16a 3a 1", __func__);
            ScanFallback = FALSE;
        }
        MY_FREE_POOL(SelfPath);
        //BREAD_CRUMB(L"%a:  16a 4", __func__);
    }

    //BREAD_CRUMB(L"%a:  17", __func__);

    //BREAD_CRUMB(L"%a:  18", __func__);
    if (GotLoader) {
        //BREAD_CRUMB(L"%a:  18a 1", __func__);
        ScanTargets = NULL;
        ScanFallback = FALSE;
    }
    else {
        //BREAD_CRUMB(L"%a:  18b 1", __func__);
        if (WholeDiskCount > 1 && (
            Volume->FSType == FS_TYPE_APFS ||
            Volume->FSType == FS_TYPE_HFSPLUS
        )) {
            //BREAD_CRUMB(L"%a:  18b 1a 1", __func__);
            ScanTargets = NULL;
        }
        else if (Volume->FSType != FS_TYPE_BTRFS) {
            //BREAD_CRUMB(L"%a:  18b 1b 1", __func__);
            ScanTargets = GlobalConfig.AlsoScan;
        }
        else {
            //BREAD_CRUMB(L"%a:  18b 1c 1", __func__);
            ScanTargets = StrDuplicate (
                GlobalConfig.AlsoScan
            );
            MergeUniqueItems (
                &ScanTargets,
                BTRFS_LOCATIONS, L','
            );
            //BREAD_CRUMB(L"%a:  18b 1c 2", __func__);
        }
        //BREAD_CRUMB(L"%a:  18b 2", __func__);
    }

    //BREAD_CRUMB(L"%a:  19", __func__);
    // Scan user-specified and/or extra default directories.
    i = 0;
    while (!GotLoader || ScanFallback) {
        Directory = FindCommaDelimited (
            ScanTargets, i++
        );
        if (Directory == NULL) break;

        //LOG_SEP(L"X");
        //BREAD_CRUMB(L"%a:  19a 1 - WHILE LOOP:- START", __func__);
        VolName = NULL;
        if (ShouldScan (
            Volume, Directory
        )) {
            //BREAD_CRUMB(L"%a:  19a 1a 1", __func__);
            SplitVolumeAndFilename (
                &Directory,
                &VolName
            );

            //BREAD_CRUMB(L"%a:  19a 1a 2", __func__);
            CleanUpPathNameSlashes (Directory);

            //BREAD_CRUMB(L"%a:  19a 1a 3", __func__);
            Length = StrLen (Directory);
            if (Length > 0) {
                //BREAD_CRUMB(L"%a:  19a 1a 3a 1", __func__);
                if (ScanLoaderDir (
                    Volume, Directory,
                    LoaderMatchPatterns, &GotLoader
                )) {
                    //BREAD_CRUMB(L"%a:  19a 1a 3a 1a 1", __func__);
                    ScanFallback = FALSE;
                }
                //BREAD_CRUMB(L"%a:  19a 1a 3a 2", __func__);
            }

            //BREAD_CRUMB(L"%a:  19a 1a 4", __func__);
            MY_FREE_POOL(VolName);
        }
        MY_FREE_POOL(Directory);

        if (GotLoader) {
            ScanFallback = FALSE;
        }

        //BREAD_CRUMB(L"%a:  19a 2 - WHILE LOOP:- END", __func__);
        //LOG_SEP(L"X");
    } // while

    if (Volume->FSType == FS_TYPE_BTRFS) {
        MY_FREE_POOL(ScanTargets);
    }

VentoyJump:
    //BREAD_CRUMB(L"%a:  20", __func__);
    // Create an entry for fallback loaders
    if (ScanFallback                                          &&
        ShouldScan  (Volume, L"EFI\\BOOT")                    &&
        FileExists  (Volume->RootDir,      FALLBACK_FULLNAME) &&
        !FilenameIn (Volume, L"EFI\\BOOT", FALLBACK_BASENAME, GlobalConfig.DontScanFiles)
    ) {
        //BREAD_CRUMB(L"%a:  20a 1", __func__);
        if (FoundVentoy) {
            //BREAD_CRUMB(L"%a:  20a 1a 1", __func__);
            TmpMsg = L"Instance: Ventoy";
        }
        else {
            //BREAD_CRUMB(L"%a:  20a 1b 1", __func__);
            TmpMsg = FALLBACK_BASENAME;
        }

        //BREAD_CRUMB(L"%a:  20a 2", __func__);
        DisplayLoader = TRUE;
        Temp = StrDuplicate (
            FALLBACK_FULLNAME
        );
        AddLoaderEntry (
            Temp, TmpMsg,
            Volume, TRUE, FALSE
        );
        MY_FREE_POOL(Temp);
        //BREAD_CRUMB(L"%a:  20a 2", __func__);
    }

    //BREAD_CRUMB(L"%a:  21 - END:- VOID", __func__);
    //LOG_DECREMENT();
    //LOG_SEP(L"X");
} // static VOID ScanEfiFiles()

// Scan internal disks for valid EFI boot loaders.
static
VOID ScanInternal (VOID) {
    UINTN VolumeIndex;


    #if REFIT_DEBUG > 0
    ALT_LOG(1, LOG_THREE_STAR_SEP,
        L"Scan for Internal Disk Volumes with Mode:- 'UEFI'"
    );
    #endif

    LOG_SEP(L"X");
    LOG_INCREMENT();
    BREAD_CRUMB(L"%a:  A - START", __func__);

    DisplayLoader = FALSE;
    for (VolumeIndex = 0; VolumeIndex < VolumesCount; VolumeIndex++) {
        if (Volumes[VolumeIndex]->DiskKind == DISK_KIND_INTERNAL) {
            ScanEfiFiles (
                Volumes[VolumeIndex]
            );
        }
    } // for

    #if REFIT_DEBUG > 0
    if (!DisplayLoader) {
        ALT_LOG(1, LOG_STAR_HEAD_SEP, L"None Found");
    }
    #endif

    BREAD_CRUMB(L"%a:  Z - END:- VOID", __func__);
    LOG_DECREMENT();
    LOG_SEP(L"X");
} // static VOID ScanInternal()

// Scan external disks for valid EFI boot loaders.
static
VOID ScanExternal (VOID) {
    UINTN VolumeIndex;


    #if REFIT_DEBUG > 0
    ALT_LOG(1, LOG_THREE_STAR_SEP,
        L"Scan for External Disk Volumes with Mode:- 'UEFI'"
    );
    #endif

    LOG_SEP(L"X");
    LOG_INCREMENT();
    BREAD_CRUMB(L"%a:  A - START", __func__);

    DisplayLoader = FALSE;
    for (VolumeIndex = 0; VolumeIndex < VolumesCount; VolumeIndex++) {
        if (Volumes[VolumeIndex]->DiskKind == DISK_KIND_EXTERNAL) {
            ScanEfiFiles (
                Volumes[VolumeIndex]
            );
        }
    } // for

    #if REFIT_DEBUG > 0
    if (!DisplayLoader) {
        ALT_LOG(1, LOG_STAR_HEAD_SEP, L"None Found");
    }
    #endif

    BREAD_CRUMB(L"%a:  Z - END:- VOID", __func__);
    LOG_DECREMENT();
    LOG_SEP(L"X");
} // static VOID ScanExternal()

// Scan internal disks for valid EFI boot loaders.
static
VOID ScanOptical (VOID) {
    UINTN VolumeIndex;


    #if REFIT_DEBUG > 0
    ALT_LOG(1, LOG_THREE_STAR_SEP,
        L"Scan for Optical Discs with Mode:- 'UEFI'"
    );
    #endif

    LOG_SEP(L"X");
    LOG_INCREMENT();
    BREAD_CRUMB(L"%a:  A - START", __func__);

    DisplayLoader = FALSE;
    for (VolumeIndex = 0; VolumeIndex < VolumesCount; VolumeIndex++) {
        if (Volumes[VolumeIndex]->DiskKind == DISK_KIND_OPTICAL) {
            ScanEfiFiles (
                Volumes[VolumeIndex]
            );
        }
    } // for

    #if REFIT_DEBUG > 0
    if (!DisplayLoader) {
        ALT_LOG(1, LOG_STAR_HEAD_SEP, L"None Found");
    }
    #endif

    BREAD_CRUMB(L"%a:  Z - END:- VOID", __func__);
    LOG_DECREMENT();
    LOG_SEP(L"X");
} // static VOID ScanOptical()

static
LOADER_ENTRY * AddToolEntry (
    IN REFIT_VOLUME *Volume,
    IN CHAR16       *LoaderPath,
    IN CHAR16       *LoaderTitle,
    IN EG_IMAGE     *Image,
    IN CHAR16        ShortcutKey,
    IN BOOLEAN       UseGraphicsMode
) {
    LOADER_ENTRY    *Entry;


    Entry = AllocateZeroPool (
        sizeof (LOADER_ENTRY)
    );
    if (Entry == NULL) {
        return NULL;
    }

    Entry->me.Title = (
        LoaderTitle != NULL
    ) ? LoaderTitle : StrDuplicate (
        L"Unknown Tool"
    );

    Entry->LoaderPath = (
        LoaderPath != NULL
    ) ? LoaderPath : NULL;

    Entry->me.Tag          = TAG_TOOL;
    Entry->me.Row          = 1;
    Entry->me.ShortcutKey  = ShortcutKey;
    Entry->me.Image        = Image;
    Entry->Volume          = Volume;
    Entry->UseGraphicsMode = GlobalConfig.GraphicsFor & GRAPHICS_FOR_TOOLS;

    AddMenuEntry (
        MainMenu,
        (REFIT_MENU_ENTRY *) Entry
    );

    return Entry;
} // static LOADER_ENTRY * AddToolEntry()

static
BOOLEAN HidePreboot (
    CHAR16   *Type
) {
    UINTN     i;
    CHAR16   *OurItem;
    CHAR16   *OurSkipList;
    BOOLEAN   FlagDontScan;


    if (MyStriCmp (
        Type, L"DontScanDirs"
    )) {
        OurSkipList = GlobalConfig.DontScanDirs;
    }
    else if (
        MyStriCmp (Type, L"DontScanFiles")
    ) {
        OurSkipList = GlobalConfig.DontScanFiles;
    }
    else {  // L"DontScanVolumes"
        OurSkipList = GlobalConfig.DontScanVolumes;
    }

    i = 0;
    FlagDontScan = FALSE;
    while (1) {
        // DA-TAG: Do *NOT* Iterate 'i' here
        OurItem = FindCommaDelimited (
            OurSkipList, i
        );
        if (OurItem == NULL) break;

        if (!MyStriCmp (
            OurItem, L"PreBoot"
        ) && !FindSubStr (
            OurItem, L"PreBoot:"
        )) {
            i++;
        }
        else {
            FlagDontScan = TRUE;
            DeleteItemFromCsvList (
                OurItem,
                &OurSkipList
            );
        }

        MY_FREE_POOL(OurItem);
    } // while {Infinite}

    return FlagDontScan;
} // static BOOLEAN HidePreboot()

static
CHAR16 GetKeyVal (
    UINTN  OurIndex
) {
    CHAR16 KeyVal;


    switch (OurIndex) {
        case 10:   KeyVal = 'B';   break;
        case 11:   KeyVal = 'C';   break;
        case 12:   KeyVal = 'D';   break;
        case 13:   KeyVal = 'E';   break;
        case 14:   KeyVal = 'F';   break;
        case 15:   KeyVal = 'G';   break;
        case 16:   KeyVal = 'H';   break;
        case 17:   KeyVal = 'J';   break;
        case 18:   KeyVal = 'K';   break;
        case 19:   KeyVal = 'L';   break;
        case 20:   KeyVal = 'M';   break;
        case 21:   KeyVal = 'N';   break;
        case 22:   KeyVal = 'P';   break;
        case 23:   KeyVal = 'Q';   break;
        case 24:   KeyVal = 'R';   break;
        case 25:   KeyVal = 'S';   break;
        case 26:   KeyVal = 'T';   break;
        case 27:   KeyVal = 'U';   break;
        case 28:   KeyVal = 'V';   break;
        case 29:   KeyVal = 'W';   break;
        case 30:   KeyVal = 'X';   break;
        case 31:   KeyVal = 'Y';   break;
        default:   KeyVal =  0;
    } // switch

    return KeyVal;
} // static CHAR16 GetKeyVal()

// Locate a single tool from the specified Locations using one of the
// specified Names and add it to the menu.
static
BOOLEAN FindToolEx (
    UINTN         Icon,
    CHAR16       *Description,
    CHAR16       *FileName,
    CHAR16       *PathName,
    BOOLEAN       FoundTool,
    REFIT_VOLUME *Volume,
    UINTN         TypeTag
) {
    #if REFIT_DEBUG > 0
    CHAR16       *ToolStr;
    #endif

    CHAR16       *TypeString;   // Do *NOT* Free
    LOADER_ENTRY *MenuEntry;


    #if REFIT_DEBUG > 0
    if (TypeTag == TAG_BASE) {
        ALT_LOG(1, LOG_LINE_NORMAL,
            L"Adding Tag for '%s' on '%s'",
            FileName, Volume->VolName
        );
    }
    #endif

    TypeString = PoolPrint (
        L"%s from %s%s via %s",
        Description,
        Volume->VolName,
        SetVolType (
            NULL,
            Volume->VolName,
            Volume->FSType
        ),
        PathName
    );

    if (TypeTag != TAG_BASE) {
        MenuEntry = AllocateZeroPool (
            sizeof (LOADER_ENTRY)
        );
        if (MenuEntry == NULL) {
            return FALSE;
        }

        MenuEntry->me.Title        = TypeString;
        MenuEntry->me.Tag          = TAG_BASE;
        MenuEntry->LoaderPath      = StrDuplicate (PathName);
        MenuEntry->Volume          = Volume;
        MenuEntry->UseGraphicsMode = GlobalConfig.GraphicsFor & GRAPHICS_FOR_TOOLS;
    }

    // DA-TAG: 'me.Row' is used as an Instance ID for Entries.
    //         That is, a proxy and not the actual screen row.
    switch (TypeTag) {
        case TAG_SHELL: {
            MenuEntry->me.Row = ShellEntryItemsCount;
            AddListElement (
                (VOID ***) &ShellEntryItems,
                &ShellEntryItemsCount, MenuEntry
            );
        }

        break;
        case TAG_MEMTEST: {
            MenuEntry->me.Row = MemTestEntryItemsCount;
            AddListElement (
                (VOID ***) &MemTestEntryItems,
                &MemTestEntryItemsCount, MenuEntry
            );
        }

        break;
        case TAG_GDISK: {
            MenuEntry->me.Row = GDiskEntryItemsCount;
            AddListElement (
                (VOID ***) &GDiskEntryItems,
                &GDiskEntryItemsCount, MenuEntry
            );
        }

        break;
        case TAG_GPTSYNC: {
            MenuEntry->me.Row = GPTSyncEntryItemsCount;
            AddListElement (
                (VOID ***) &GPTSyncEntryItems,
                &GPTSyncEntryItemsCount, MenuEntry
            );
        }

        break;
        case TAG_FWUPDATE: {
            MenuEntry->me.Row = FwUpdateEntryItemsCount;
            AddListElement (
                (VOID ***) &FwUpdateEntryItems,
                &FwUpdateEntryItemsCount, MenuEntry
            );
        }

        break;
        case TAG_MOK: {
            MenuEntry->me.Row = MOKEntryItemsCount;
            AddListElement (
                (VOID ***) &MOKEntryItems,
                &MOKEntryItemsCount, MenuEntry
            );
        }

        break;
        default: {
            AddToolEntry (
                Volume,
                StrDuplicate (PathName),
                TypeString,
                BuiltinIcon (Icon), 0,
                GlobalConfig.GraphicsFor & GRAPHICS_FOR_TOOLS
            );
        }
    } // switch

    #if REFIT_DEBUG > 0
    if (TypeTag == TAG_BASE) {
        ToolStr = PoolPrint (
            L"Added Item:- '%-18s     :::     %s'",
            Description, PathName
        );

        ALT_LOG(1, LOG_THREE_STAR_END, L"%s", ToolStr);

        if (FoundTool) {
            LOG_MSG("%s%s", OffsetNext, Spacer);
        }
        LOG_MSG("%s", ToolStr);
        MY_FREE_POOL(ToolStr);
    }
    #endif

    return TRUE;
} // static BOOLEAN FindToolEx()

// Locate a single tool within the specified 'Locations'
// with one of the specified 'Names' and add to the menu.
BOOLEAN FindTool (
    CHAR16  *Locations,
    CHAR16  *Names,
    CHAR16  *Description,
    UINTN    Icon,
    BOOLEAN  SelfVolOnly,
    BOOLEAN  ScanMultiple,
    UINTN    TypeTag
) {
    UINTN    i, j;
    UINTN    Index;
    CHAR16  *VolName;
    CHAR16  *DirName;
    CHAR16  *FileName;
    CHAR16  *PathName;
    CHAR16  *PrevFind;
    BOOLEAN  VolMatch;
    BOOLEAN  FoundTool;
    BOOLEAN  BreakLoop;
    BOOLEAN  MemTestRun;


    if (Names == NULL) {
        return FALSE;
    }

    VolName   =  NULL;
    DirName   =  NULL;
    PrevFind  =  NULL;
    FoundTool = FALSE;
    BreakLoop = FALSE;

    MemTestRun = IsStriStr (Locations, L"\\memtest");

    i = 0;
    while (!BreakLoop) {
        DirName = FindCommaDelimited (
            Locations, i++
        );
        if (DirName == NULL) break;

        if (MemTestRun) {
            if (MyStriCmp (
                Locations, MEMTEST_LOCATIONS
            )) {
                if (MyStrBegins (
                    SelfDirPath, DirName
                )) {
                    MY_FREE_POOL(DirName);

                    continue;
                }
            }
        }

        SplitVolumeAndFilename (&DirName, &VolName);
        if (SelfVolOnly) {
            VolMatch = (
                VolName == NULL                           ||
                MyStriCmp (VolName, SelfVolume->FsName)   ||
                MyStriCmp (VolName, SelfVolume->PartName) ||
                MyStriCmp (VolName, SelfVolume->VolName)
            );

            if (!VolMatch) {
                MY_FREE_POOL(DirName);
                MY_FREE_POOL(VolName);

                continue;
            }
        }

        j = 0;
        while (!BreakLoop) {
            FileName = FindCommaDelimited (
                Names, j++
            );
            if (FileName == NULL) break;

            if (MyStriCmp (
                FileName, FALLBACK_BASENAME
            )) {
                if (!MemTestRun ||
                    !IsStriStr (DirName, L"\\memtest")
                ) {
                    MY_FREE_POOL(FileName);

                    continue;
                }
            }

            PathName = StrDuplicate (DirName);
            MergeStrings (
                &PathName, FileName,
                MyStriCmp (PathName, L"\\") ? 0 : L'\\'
            );

            if (SelfVolOnly) {
                if (!FileExists (
                    SelfVolume->RootDir, DirName
                ) || !IsValidTool (
                    SelfVolume, PathName
                )) {
                    MY_FREE_POOL(PathName);
                    MY_FREE_POOL(FileName);

                    continue;
                }

                FindToolEx (
                    Icon, Description,
                    FileName, PathName,
                    FoundTool, SelfVolume, TypeTag
                );

                FoundTool = TRUE;
            }
            else {
                for (Index = 0; Index < VolumesCount; Index++) {
                    VolMatch = (
                        VolName == NULL                               ||
                        MyStriCmp (VolName, Volumes[Index]->VolName)  ||
                        MyStriCmp (VolName, Volumes[Index]->PartName) ||
                        MyStriCmp (VolName, Volumes[Index]->FsName)
                    );

                    if (!VolMatch                                      ||
                        Volumes[Index]->RootDir == NULL                ||
                        !FileExists (Volumes[Index]->RootDir, DirName) ||
                        !IsValidTool (Volumes[Index], PathName)
                    ) {
                        // No Free Here
                        continue;
                    }

                    if (PrevFind == NULL) {
                        PrevFind = StrDuplicate (PathName);
                    }
                    else {
                        if (IsListItem (
                            PathName, PrevFind
                        )) {
                            // No Free Here
                            continue;
                        }

                        MergeStrings (&PrevFind, PathName, L',');
                    }

                    FindToolEx (
                        Icon, Description,
                        FileName, PathName,
                        FoundTool, Volumes[Index], TypeTag
                    );

                    FoundTool = TRUE;
                } // for

                if (!ScanMultiple && FoundTool) {
                    BreakLoop = TRUE;
                }
            }

            MY_FREE_POOL(PathName);
            MY_FREE_POOL(FileName);
        } // while Names

        MY_FREE_POOL(PrevFind);
        MY_FREE_POOL(DirName);
        MY_FREE_POOL(VolName);
    } // while Locations

    return FoundTool;
} // BOOLEAN FindTool()

// Scan options stored in UEFI firmware's boot list.
// Adds discovered and allowed items to the specified Row.
// If MatchThis != NULL, only adds items with labels containing
//   any element of the MatchThis comma-delimited string; otherwise,
//   searches for items that do not match GlobalConfig.DontScanFirmware
//   or the contents of the HiddenFirmware UEFI variable.
// If Icon != NULL, uses the specified icon; otherwise
//   tries to find one to match the label.
VOID ScanFirmwareDefined (
    IN UINTN         Row,
    IN CHAR16       *MatchThis  OPTIONAL,
    IN EG_IMAGE     *Icon       OPTIONAL,
    IN UINTN         TypeTag
) {
    #if REFIT_DEBUG > 0
    EFI_STATUS       Status;
    #endif

    UINTN            index;
    CHAR16          *SkipThese;
    CHAR16          *OneItem;
    BOOLEAN          ScanIt;
    BOOT_ENTRY_LIST *ThisEntry;
    BOOT_ENTRY_LIST *BootEntries;


    #if REFIT_DEBUG > 0
    LOG_SEP(L"X");
    LOG_INCREMENT();
    BREAD_CRUMB(L"%a:  A - START", __func__);

    if (Row == 0) {
        ALT_LOG(1, LOG_THREE_STAR_SEP, L"Firmware Defined Boot Options");
    }
    #endif

    SkipThese = ReadHiddenTags (L"HiddenFirmware");

    if (GlobalConfig.DontScanFirmware != NULL) {
        if (SkipThese == NULL) {
            SkipThese = StrDuplicate (
                GlobalConfig.DontScanFirmware
            );
        }
        else {
            MergeUniqueItems (
                &SkipThese, GlobalConfig.DontScanFirmware, L','
            );
        }
    }

    if (Row == 0) {
        if (SkipThese == NULL) {
            SkipThese = StrDuplicate (L"shell");
        }
        else {
            MergeUniqueStrings (
                &SkipThese, L"shell", L','
            );
        }
    }

    #if REFIT_DEBUG > 0
    Status = EFI_NOT_FOUND;

    ALT_LOG(1, LOG_LINE_NORMAL,
        L"Firmware Defined Option Scan Match List:- '%s'",
        (
            MatchThis != NULL
        ) ? MatchThis : L"NULL"
    );

    ALT_LOG(1, LOG_LINE_NORMAL,
        L"Firmware Defined Option Scan Exclusions:- '%s'",
        (
            SkipThese != NULL
        ) ? SkipThese : L"NULL"
    );
    #endif

    BootEntries = FindBootOrderEntries();
    ThisEntry   =            BootEntries;

    while (ThisEntry != NULL) {
        ScanIt = FALSE;

        if (MatchThis == NULL) {
            if (SkipThese == NULL || !IsListItemSubstringIn (
                ThisEntry->BootEntry.Label, SkipThese
            )) {
                ScanIt = TRUE;
            }
        }
        else {
            index = 0;
            while (!ScanIt) {
                OneItem = FindCommaDelimited (
                    MatchThis, index++
                );
                if (OneItem == NULL) break;

                if (IsStriStr (
                    ThisEntry->BootEntry.Label, OneItem
                ) && !IsListItemSubstringIn (
                    ThisEntry->BootEntry.Label, SkipThese
                )) {
                    ScanIt = TRUE;
                }

                MY_FREE_POOL(OneItem);
            } // while
        }

        if (ScanIt) {
            AddEfiLoaderEntry (
                ThisEntry->BootEntry.DevPath,
                ThisEntry->BootEntry.Label,
                ThisEntry->BootEntry.BootNum,
                Row, Icon, TypeTag
            );

            #if REFIT_DEBUG > 0
            if (EFI_ERROR(Status)) {
                Status = EFI_SUCCESS;
            }
            #endif
        }

        ThisEntry = ThisEntry->NextBootEntry;
    } // while

    MY_FREE_POOL(SkipThese);
    DeleteBootOrderEntries (BootEntries);

    #if REFIT_DEBUG > 0
    ALT_LOG(1, LOG_THREE_STAR_END,
        L"Evaluate and Add Firmware Defined Options:- '%r'", Status
    );
    #endif

    BREAD_CRUMB(L"%a:  Z - END:- VOID", __func__);
    LOG_DECREMENT();
    LOG_SEP(L"X");
} // VOID ScanFirmwareDefined()

// Default volume badge icon based on disk kind
EG_IMAGE * GetDiskBadge (
    IN UINT8  DiskType
) {
    EG_IMAGE *Badge;


    if (GlobalConfig.HideUIFlags & HIDEUI_FLAG_BADGES) {
        #if REFIT_DEBUG > 0
        ALT_LOG(1, LOG_THREE_STAR_MID,
            L"Skip ... Config Setting is Active:- 'HideUI Badges'"
        );
        #endif

        return NULL;
    }

    switch (DiskType) {
        case BBS_HARDDISK: Badge = BuiltinIcon (BUILTIN_ICON_VOL_INTERNAL); break;
        case BBS_USB:      Badge = BuiltinIcon (BUILTIN_ICON_VOL_EXTERNAL); break;
        case BBS_CDROM:    Badge = BuiltinIcon (BUILTIN_ICON_VOL_OPTICAL) ; break;
        default:           Badge = NULL;
    } // switch

    return Badge;
} // EG_IMAGE * GetDiskBadge()

// Checks to see if a specified file seems to be a valid tool.
// Returns TRUE if it passes all tests, FALSE otherwise
BOOLEAN IsValidTool (
    REFIT_VOLUME *BaseVolume,
    CHAR16       *PathName
) {
    #if REFIT_DEBUG > 0
    BOOLEAN       CheckMute = FALSE;
    #endif

    UINTN         i;
    CHAR16       *DontVolName;
    CHAR16       *TestVolName;
    CHAR16       *TestPathName;
    CHAR16       *TestFileName;
    CHAR16       *DontPathName;
    CHAR16       *DontFileName;
    CHAR16       *DontScanThis;
    CHAR16       *DontScanTools;
    BOOLEAN       retval;


    if (!FileExists (
        BaseVolume->RootDir, PathName
    )) {
        // Early return ... File does not exist
        return FALSE;
    }

    #if REFIT_DEBUG > 0
    MY_MUTELOGGER_SET;
    #endif
    retval = IsValidLoader (BaseVolume->RootDir, PathName);
    #if REFIT_DEBUG > 0
    MY_MUTELOGGER_OFF;
    #endif

    if (!retval) {
        // Early return
        return FALSE;
    }

    if (gHiddenTools == NULL) {
        #if REFIT_DEBUG > 0
        MY_MUTELOGGER_SET;
        #endif

        DontScanTools = ReadHiddenTags (L"HiddenTools");
        gHiddenTools  = (DontScanTools != NULL)
            ? StrDuplicate (DontScanTools)
            : StrDuplicate (L"NotSet");

        #if REFIT_DEBUG > 0
        MY_MUTELOGGER_OFF;
        #endif
    }
    else if (!MyStriCmp (
        gHiddenTools, L"NotSet"
    )) {
        DontScanTools = StrDuplicate (gHiddenTools);
    }
    else {
        DontScanTools = NULL;
    }

    if (GlobalConfig.DontScanTools) {
        MergeUniqueStrings (
            &DontScanTools, GlobalConfig.DontScanTools, L','
        );
    }

    if (DontScanTools == NULL) {
        // Early return ... Assume valid
        return TRUE;
    }

    #if REFIT_DEBUG > 0
    ALT_LOG(1, LOG_LINE_NORMAL,
        L"Check File is Valid:- '%s'",
        PathName
    );
    #endif

    retval       = TRUE;
    TestVolName  = TestPathName = TestFileName = NULL;
    DontPathName = DontFileName = DontVolName  = NULL;
    SplitPathName (
        PathName, &TestVolName,
        &TestPathName, &TestFileName
    );

    i = 0;
    while (retval) {
        DontScanThis = FindCommaDelimited (
            DontScanTools, i++
        );
        if (DontScanThis == NULL) break;

        SplitPathName (
            DontScanThis, &DontVolName,
            &DontPathName, &DontFileName
        );

        if (MyStriCmp (
            TestFileName, DontFileName
        ) && (
            !DontPathName ||
            MyStriCmp (
                TestPathName, DontPathName
            )
        ) && (
            !DontVolName  ||
            VolumeMatchesDescription (
                BaseVolume, DontVolName
            )
        )) {
            retval = FALSE;
        }

        MY_FREE_POOL(DontVolName);
        MY_FREE_POOL(DontPathName);
        MY_FREE_POOL(DontFileName);
        MY_FREE_POOL(DontScanThis);
    } // while

    MY_FREE_POOL(TestVolName);
    MY_FREE_POOL(TestPathName);
    MY_FREE_POOL(TestFileName);
    MY_FREE_POOL(DontScanTools);

    return retval;
} // BOOLEAN IsValidTool()

// Locates boot loaders.
// NOTE: This assumes that GlobalConfig.LegacyType is correctly set.
VOID ScanForBootloaders (VOID) {
    #if REFIT_DEBUG > 0
    UINTN     Specials;
    CHAR16   *MsgStr;
    CHAR16   *TmpStr;
    CHAR16   *LogSection;
    BOOLEAN   LogNewLine;
    BOOLEAN   TmpLevel;
    BOOLEAN   GotTool;
    #endif

    UINTN     i;
    UINTN     SetOptions;
    UINTN     KeyNum;
    CHAR16    KeyTxt;                // NB: Not Pointer
    CHAR16   *HiddenTags;
    CHAR16   *HiddenLegacy;
    CHAR16   *OrigDontScanDirs;
    CHAR16   *OrigDontScanFiles;
    CHAR16   *OrigDontScanVolumes;
    BOOLEAN   AmendedDontScan;
    BOOLEAN   HandledPreboot;
    BOOLEAN   ScanForLegacy;


    ScanningLoaders = TRUE;

    #if REFIT_DEBUG > 0
    ALT_LOG(1, LOG_BLANK_LINE_SEP, L"X");
    MsgStr = StrDuplicate (
        L"S E E K   I N S T A N C E   L O A D E R S"
    );
    ALT_LOG(1, LOG_LINE_SEPARATOR, L"%s", MsgStr);
    LOG_MSG("%s", MsgStr);
    LOG_MSG("\n");
    MY_FREE_POOL(MsgStr);
    #endif

    LOG_SEP(L"X");
    LOG_INCREMENT();
    BREAD_CRUMB(L"%a:  A - START", __func__);

    // Determine up-front if we will be scanning for legacy loaders
    ScanForLegacy = FALSE;
    for (i = 0; i < NUM_SCAN_OPTIONS; i++) {
        if (GlobalConfig.ScanFor[i] == 'c' || GlobalConfig.ScanFor[i] == 'C' ||
            GlobalConfig.ScanFor[i] == 'h' || GlobalConfig.ScanFor[i] == 'H' ||
            GlobalConfig.ScanFor[i] == 'b' || GlobalConfig.ScanFor[i] == 'B'
        ) {
            ScanForLegacy = TRUE;
            break;
        }
    } // for

    // Update NVRAM boot manager list if this is UEFI legacy type unit,
    // scanning for legacy loaders and deep legacy scan is active
    if (ScanForLegacy                            &&
        GlobalConfig.DeepLegacyScan              &&
        GlobalConfig.LegacyType == LEGACY_TYPE_UEFI
    ) {
        BdsDeleteAllInvalidLegacyBootOptions();
        BdsAddNonExistingLegacyBootOptions();
    }

    OrigDontScanFiles = OrigDontScanVolumes = NULL;
    if (GlobalConfig.HiddenTags) {
        // Temporarily add the contents of the HiddenTags and HiddenLegacy variables
        // to GlobalConfig.DontScanFiles and GlobalConfig.DontScanVolumes to avoid
        // reloading these variables in several functions called from this one.
        // Back the original contents up first to allow them to be restored later.
        // Not applied to GlobalConfig.DontScanFirmware and GlobalConfig.DontScanTools
        // as they only used in one function each. It is therefore easier to create
        // temporary variables for the merged contents there instead.
        OrigDontScanFiles   = StrDuplicate (GlobalConfig.DontScanFiles);
        OrigDontScanVolumes = StrDuplicate (GlobalConfig.DontScanVolumes);

        // Add hidden tags to two GlobalConfig.DontScan* variables.
        HiddenTags = ReadHiddenTags (L"HiddenTags");
        if (HiddenTags != NULL && StrLen (
            HiddenTags
        ) > 0) {
            #if REFIT_DEBUG > 0
            ALT_LOG(1, LOG_LINE_NORMAL,
                L"Merge HiddenTags into 'Dont Scan Files':- '%s'",
                HiddenTags
            );
            ALT_LOG(1, LOG_BLANK_LINE_SEP, L"X");
            #endif

            MergeStrings (&GlobalConfig.DontScanFiles, HiddenTags, L',');
        }
        MY_FREE_POOL(HiddenTags);

        HiddenLegacy = ReadHiddenTags (L"HiddenLegacy");
        if (HiddenLegacy != NULL && StrLen (
            HiddenLegacy
        ) > 0) {
            #if REFIT_DEBUG > 0
            ALT_LOG(1, LOG_LINE_NORMAL,
                L"Merge HiddenLegacy into 'Dont Scan Volumes':- '%s'",
                HiddenLegacy
            );
            ALT_LOG(1, LOG_BLANK_LINE_SEP, L"X");
            #endif

            MergeStrings (&GlobalConfig.DontScanVolumes, HiddenLegacy, L',');
        }

        MY_FREE_POOL(HiddenLegacy);
    } // if GlobalConfig.HiddenTags

    // DA-TAG: Override Hidden/Disabled PreBoot Volumes if SyncAPFS is Active
    OrigDontScanDirs =  NULL;
    AmendedDontScan  = FALSE;
    if (GlobalConfig.SyncAPFS) {
        OrigDontScanDirs = StrDuplicate (GlobalConfig.DontScanDirs);

        if (GlobalConfig.DontScanDirs != NULL) {
            HandledPreboot = HidePreboot (L"DontScanDirs");
            if (HandledPreboot && !AmendedDontScan) {
                AmendedDontScan = TRUE;
            }
        } // if GlobalConfig.DontScanDirs

        if (GlobalConfig.DontScanFiles != NULL) {
            HandledPreboot = HidePreboot (L"DontScanFiles");
            if (HandledPreboot && !AmendedDontScan) {
                AmendedDontScan = TRUE;
            }
        } // if GlobalConfig.DontScanFiles

        if (GlobalConfig.DontScanVolumes != NULL) {
            HandledPreboot = HidePreboot (L"DontScanVolumes");
            if (HandledPreboot && !AmendedDontScan) {
                AmendedDontScan = TRUE;
            }
        } // if GlobalConfig.DontScanVolumes

        #if REFIT_DEBUG > 0
        if (AmendedDontScan) {
            ALT_LOG(1, LOG_STAR_SEPARATOR,
                L"Sync PreBoot Volumes in 'Dont Scan' Lists ... Config Setting *IS NOT* Active:- 'disable_apfs_sync'"
            );
        }
        #endif
    } // if GlobalConfig.SyncAPFS

    // Get count of options set to be scanned
    SetOptions = 0;
    for (i = 0; i < NUM_SCAN_OPTIONS; i++) {
        switch (GlobalConfig.ScanFor[i]) {
            case 'm': case 'M':
            case 'i': case 'I':
            case 'h': case 'H':
            case 'e': case 'E':
            case 'b': case 'B':
            case 'o': case 'O':
            case 'c': case 'C':
            case 'n': case 'N':
            case 'f': case 'F':
            SetOptions = SetOptions + 1;
        } // switch
    } // for

    #if REFIT_DEBUG > 0
    LogNewLine = FALSE;
    #endif

    // Scan for loaders and tools, add them to the menu
    for (i = 0; i <= SetOptions; i++) {
        switch (GlobalConfig.ScanFor[i]) {
            case 'm': case 'M': {
                #if REFIT_DEBUG > 0
                if (LogNewLine) {
                    LOG_MSG("\n");
                    ALT_LOG(1, LOG_BLANK_LINE_TWO, L"X");
                }
                LogNewLine = TRUE;

                LOG_MSG("Scan Manual:");
                ALT_LOG(1, LOG_THREE_STAR_SEP,
                    L"Scan for User Defined Stanzas"
                );
                #endif

                ScanUserConfigured (GlobalConfig.ConfigFilename);
                break;
            }

            case 'i': case 'I': {
                #if REFIT_DEBUG > 0
                if (LogNewLine) {
                    LOG_MSG("\n");
                    ALT_LOG(1, LOG_BLANK_LINE_TWO, L"X");
                }
                LogNewLine = TRUE;

                LOG_MSG("Scan Internal:");
                #endif

                ScanInternal();
                break;
            }

            case 'h': case 'H': {
                #if REFIT_DEBUG > 0
                if (LogNewLine) {
                    LOG_MSG("\n");
                    ALT_LOG(1, LOG_BLANK_LINE_TWO, L"X");
                }
                LogNewLine = TRUE;

                LOG_MSG("Scan Internal (Legacy):");
                #endif

                ScanLegacyInternal();
                break;
            }

            case 'e': case 'E': {
                #if REFIT_DEBUG > 0
                if (LogNewLine) {
                    LOG_MSG("\n");
                    ALT_LOG(1, LOG_BLANK_LINE_TWO, L"X");
                }
                LogNewLine = TRUE;

                LOG_MSG("Scan External:");
                #endif

                ScanExternal();
                break;
            }

            case 'b': case 'B': {
                #if REFIT_DEBUG > 0
                if (LogNewLine) {
                    LOG_MSG("\n");
                    ALT_LOG(1, LOG_BLANK_LINE_TWO, L"X");
                }
                LogNewLine = TRUE;

                LOG_MSG("Scan External (Legacy):");
                #endif

                ScanLegacyExternal();
                break;
            }

            case 'o': case 'O': {
                #if REFIT_DEBUG > 0
                if (LogNewLine) {
                    LOG_MSG("\n");
                    ALT_LOG(1, LOG_BLANK_LINE_TWO, L"X");
                }
                LogNewLine = TRUE;

                LOG_MSG("Scan Optical:");
                #endif

                ScanOptical();
                break;
            }

            case 'c': case 'C': {
                #if REFIT_DEBUG > 0
                if (LogNewLine) {
                    LOG_MSG("\n");
                    ALT_LOG(1, LOG_BLANK_LINE_TWO, L"X");
                }
                LogNewLine = TRUE;

                LOG_MSG("Scan Optical (Legacy):");
                #endif

                ScanLegacyDisc();
                break;
            }

            case 'n': case 'N': {
                #if REFIT_DEBUG > 0
                if (LogNewLine) {
                    LOG_MSG("\n");
                    ALT_LOG(1, LOG_BLANK_LINE_TWO, L"X");
                }
                LogNewLine = TRUE;

                LOG_MSG("Scan Net Boot:");
                #endif

                ScanNetboot();
                break;
            }

            case 'f': case 'F': {
                #if REFIT_DEBUG > 0
                if (LogNewLine) {
                    LOG_MSG("\n");
                    ALT_LOG(1, LOG_BLANK_LINE_TWO, L"X");
                }
                LogNewLine = TRUE;

                LOG_MSG("Scan Firmware:");
                #endif

                ScanFirmwareDefined (0, NULL, NULL, TAG_BASE);
                break;
            }
        } // switch
    } // for

    #if REFIT_DEBUG > 0
    // Reset
    LogNewLine = FALSE;
    #endif

    if (GlobalConfig.HiddenTags) {
        // Restore the backed-up GlobalConfig.DontScan* variables
        MY_FREE_POOL(GlobalConfig.DontScanFiles);
        MY_FREE_POOL(GlobalConfig.DontScanVolumes);
        GlobalConfig.DontScanFiles   = OrigDontScanFiles;
        GlobalConfig.DontScanVolumes = OrigDontScanVolumes;
    }

    if (!AmendedDontScan) {
        MY_FREE_POOL(OrigDontScanDirs);
    }

    if (OrigDontScanDirs != NULL) {
        // Restore the stashed GlobalConfig.DontScanDirs variable
        MY_FREE_POOL(GlobalConfig.DontScanDirs);
        GlobalConfig.DontScanDirs = OrigDontScanDirs;
    }

    do { // Nested Level 1
        if (MainMenu->EntryCount == 0) {
            #if REFIT_DEBUG > 0
            MsgStr = StrDuplicate (
                L"Could *NOT* Locate Valid Instance Loaders"
            );
            TmpLevel = (
                GlobalConfig.LogLevel == 0
            ) ? TRUE : FALSE;
            if (TmpLevel) {
                GlobalConfig.LogLevel = 1;
            }
            ALT_LOG(1, LOG_STAR_SEPARATOR, L"%s", MsgStr);
            if (TmpLevel) {
                GlobalConfig.LogLevel = 0;
            }
            MY_FREE_POOL(MsgStr);
            #endif

            break;
        }

        // Assign shortcut keys
        #if REFIT_DEBUG > 0
        ALT_LOG(1, LOG_STAR_HEAD_SEP,
            L"Located %d Instance Loader%s",
            MainMenu->EntryCount,
            (MainMenu->EntryCount == 1) ? L"" : L"s"
        );
        ALT_LOG(1, LOG_BLANK_LINE_SEP, L"X");

        LogSection = L"A S S I G N   S H O R T C U T   K E Y S";
        ALT_LOG(1, LOG_LINE_SEPARATOR, L"%s", LogSection);
        LOG_MSG("\n\n");
        LOG_MSG("%s", LogSection);
        LOG_MSG("\n");

        if (GlobalConfig.DirectBoot) {
            MsgStr = StrDuplicate (
                L"Skip Shortcut Key Setup ... 'DirectBoot' is Active"
            );
            LOG_MSG("INFO: %s", MsgStr);
        }
        else {
            MsgStr = StrDuplicate (L"Set Shortcuts");
            LOG_MSG("%s:", MsgStr);
        }

        ALT_LOG(1, LOG_LINE_NORMAL, L"%s", MsgStr);
        MY_FREE_POOL(MsgStr);
        #endif

        do { // Nested Level 2
            if (GlobalConfig.DirectBoot) {
                break;
            }

            KeyNum = 0;
            for (i = 0; i < MainMenu->EntryCount; i++) {
                if (MainMenu->Entries[i]->Row != 0) {
                    // Only process loaders
                    continue;
                }

                if (KeyNum > 8) {
                    // Hit limit of 9 loaders for this block
                    // Loaders 10 to 31 handled later if present
                    break;
                }

                // Set shortcut key (numerical)
                MainMenu->Entries[i]->ShortcutKey = (CHAR16) ('1' + KeyNum);
                KeyNum += 1;

                #if REFIT_DEBUG > 0
                MsgStr = PoolPrint (
                    L"Set Key '%d' to Run - '%s'",
                    KeyNum, MainMenu->Entries[i]->Title
                );
                ALT_LOG(1, LOG_LINE_NORMAL, L"%s", MsgStr);
                LOG_MSG("%s  - %s", OffsetNext, MsgStr);
                MY_FREE_POOL(MsgStr);
                #endif
            }  // for

            #if REFIT_DEBUG > 0
            Specials = 0;
            GotTool = IsToolSet (TAG_ABOUT);
            if (GotTool) {
                ++Specials;
                MsgStr = PoolPrint (
                    L"Set Key 'A' to Run * '%s'",
                    LABEL_ABOUT
                );
            }
            else {
                // Use GotTool as proxy here
                if (MainMenu->EntryCount > 9) {
                    // Set 'True' if EntryCount is high enough
                    GotTool = TRUE;
                }
                else {
                    // Set 'True' if Shutdown tool is set
                    GotTool = IsToolSet (TAG_SHUTDOWN);
                }

                if (GotTool) {
                    MsgStr = StrDuplicate (
                        L"Set Key 'A'          'Not Used'"
                    );
                }
            }
            if (GotTool) {
                if (KeyNum > 8) {
                    // Tag Key 0
                    TmpStr = L"Set Key '0'          'Reserved'";
                    ALT_LOG(1, LOG_LINE_NORMAL, L"%s", TmpStr);
                    LOG_MSG("%s  - %s", OffsetNext, TmpStr);
                }

                ALT_LOG(1, LOG_LINE_NORMAL, L"%s", MsgStr);
                LOG_MSG("%s  - %s", OffsetNext, MsgStr);
                MY_FREE_POOL(MsgStr);
            }
            #endif

            do { // Nested Level 3
                if (MainMenu->EntryCount < 10) {
                    break;
                }

                KeyNum = 9;
                for (i = 9; i < MainMenu->EntryCount; i++) {
                    if (MainMenu->Entries[i]->Row != 0) {
                        // Only process loaders
                        continue;
                    }

                    if (KeyNum > 30) {
                        // Hit limit for loader shortcuts
                        break;
                    }

                    // Set shortcut key (alphabetical)
                    KeyNum += 1;
                    KeyTxt  = GetKeyVal (KeyNum);
                    if (KeyTxt != 0) {
                        MainMenu->Entries[i]->ShortcutKey = KeyTxt;

                        #if REFIT_DEBUG > 0
                        if (KeyTxt == 'J' || KeyTxt == 'P') {
                            MsgStr = PoolPrint (
                                L"Set Key '%s'          'Not Used'",
                                (KeyTxt == 'J') ? L"I" : L"O"
                            );
                            ALT_LOG(1, LOG_LINE_NORMAL, L"%s", MsgStr);
                            LOG_MSG("%s  - %s", OffsetNext, MsgStr);
                            MY_FREE_POOL(MsgStr);
                        }

                        MsgStr = PoolPrint (
                            L"Set Key '%c' to Run - '%s'",
                            KeyTxt, MainMenu->Entries[i]->Title
                        );
                        ALT_LOG(1, LOG_LINE_NORMAL, L"%s", MsgStr);
                        LOG_MSG("%s  - %s", OffsetNext, MsgStr);
                        MY_FREE_POOL(MsgStr);
                        #endif
                    }
                }  // for
            } while (0); // This 'loop' only runs once ... Nested Level 3

            #if REFIT_DEBUG > 0
            GotTool = IsToolSet (TAG_SHUTDOWN);
            if (GotTool) {
                ++Specials;
                MsgStr = PoolPrint (
                    L"Set Key 'Z' to Run * '%s'",
                    LABEL_SHUTDOWN
                );
                ALT_LOG(1, LOG_LINE_NORMAL, L"%s", MsgStr);
                LOG_MSG("%s  - %s", OffsetNext, MsgStr);
                MY_FREE_POOL(MsgStr);
            }
            MsgStr = PoolPrint (
                L"Assigned Shortcut Key%s to %d of %d Applicable Item%s",
                ((i + Specials) == 1) ? L"" : L"s",
                ( i + Specials),
                ( MainMenu->EntryCount + Specials),
                ((MainMenu->EntryCount + Specials) == 1) ? L"" : L"s"
            );
            LOG_MSG("\n\n");
            LOG_MSG("INFO: %s", MsgStr);
            ALT_LOG(1, LOG_STAR_HEAD_SEP, L"%s", MsgStr);
            LOG_MSG("\n\n");
            MY_FREE_POOL(MsgStr);
            #endif
        } while (0); // This 'loop' only runs once ... Nested Level 2
    } while (0); // This 'loop' only runs once ... Nested Level 1

    // Wait for user acknowledgement if there were errors
    FinishTextScreen (FALSE);

    ScanningLoaders = FALSE;

    BREAD_CRUMB(L"%a:  Z - END:- VOID", __func__);
    LOG_DECREMENT();
    LOG_SEP(L"X");
} // VOID ScanForBootloaders()

#if REFIT_DEBUG > 0
VOID LogAddTool (
    CHAR16 *ToolName
) {
    CHAR16 *ToolStr;


    ToolStr = PoolPrint (
        L"Added Item:- '%s'",
        ToolName
    );
    ALT_LOG(1, LOG_THREE_STAR_END, L"%s", ToolStr);
    LOG_MSG("%s", ToolStr);
    MY_FREE_POOL(ToolStr);
} // VOID LogAddTool()

VOID LogSkipTool (
    CHAR16 *ToolName
) {
    CHAR16 *ToolStr;


    ToolStr = PoolPrint (
        L"Could *NOT* Load Item:- '%s'",
        ToolName
    );
    ALT_LOG(1, LOG_THREE_STAR_END, L"%s", ToolStr);
    LOG_MSG("*_ WARN _*    %s", ToolStr);
    MY_FREE_POOL(ToolStr);
} // VOID LogSkipTool()
#endif

// Add the second-row tags containing built-in and external tools
VOID ScanForTools (VOID) {
    #if REFIT_DEBUG > 0
    BOOLEAN           CheckMute = FALSE;
    CHAR16           *ToolStr;
    CHAR16           *LogSection = L"H A N D L E   T O O L   O P T I O N S";
    #endif

    EFI_STATUS        Status    ;
    VOID             *ItemBuffer;
    UINTN             ToolTotal ;
    UINTN             i         ;
    UINT64            osind     ;
    UINT32            CsrValue  ;
    CHAR16           *ToolName  ;

    REFIT_MENU_ENTRY *MenuEntryHiddenTags;
    REFIT_MENU_ENTRY *MenuEntryBootOrder ;
    REFIT_MENU_ENTRY *MenuEntryShutdown  ;
    REFIT_MENU_ENTRY *MenuEntryReset     ;
    REFIT_MENU_ENTRY *MenuEntryExit      ;
    REFIT_MENU_ENTRY *MenuEntryAbout     ;
    REFIT_MENU_ENTRY *MenuEntryInstall   ;
    REFIT_MENU_ENTRY *MenuEntryFirmware  ;
    REFIT_MENU_ENTRY *MenuEntryRotateCSR ;

    REFIT_MENU_ENTRY *MenuEntryPreFwUpdateTool;
    REFIT_MENU_ENTRY *MenuEntryPreRecoveryMac ;
    REFIT_MENU_ENTRY *MenuEntryPreCleanNvram  ;
    REFIT_MENU_ENTRY *MenuEntryPreGDiskTool   ;
    REFIT_MENU_ENTRY *MenuEntryPreGPTSync     ;
    REFIT_MENU_ENTRY *MenuEntryPreNetBoot     ;
    REFIT_MENU_ENTRY *MenuEntryPreMokTool     ;
    REFIT_MENU_ENTRY *MenuEntryPreMemTest     ;
    REFIT_MENU_ENTRY *MenuEntryPreShellEFI    ;
    REFIT_MENU_ENTRY *MenuEntryPreRecoveryWin ;


    #if REFIT_DEBUG > 0
    ALT_LOG(1, LOG_BLANK_LINE_SEP, L"X");
    ALT_LOG(1, LOG_LINE_SEPARATOR, L"%s", LogSection);
    LOG_MSG("%s", LogSection);

    LOG_SEP(L"X");
    LOG_INCREMENT();
    BREAD_CRUMB(L"%a:  A - START", __func__);
    #endif

    if (GlobalConfig.DirectBoot) {
        #if REFIT_DEBUG > 0
        LogSection = L"INFO: Tool Options:- Skip ... 'DirectBoot' is Active";
        ALT_LOG(1, LOG_THREE_STAR_MID, L"%s", LogSection);
        ALT_LOG(1, LOG_BLANK_LINE_SEP, L"X");
        LOG_MSG("\n");
        LOG_MSG("%s", LogSection);
        LOG_MSG("\n\n");
        #endif

        BREAD_CRUMB(L"%a:  Aa 1 - END:- VOID ... Exit on DirectBoot", __func__);
        LOG_DECREMENT();
        LOG_SEP(L"X");

        // Early Return
        return;
    }

    ToolTotal = 0;
    for (i = 0; i < NUM_TOOLS; i++) {
        switch (GlobalConfig.ShowTools[i]) {
            case TAG_ABOUT:         break;
            case TAG_SHELL:         break;
            case TAG_BOOTORDER:     break;
            case TAG_CLEAN_NVRAM:   break;
            case TAG_CSR_ROTATE:    break;
            case TAG_FIRMWARE:      break;
            case TAG_FWUPDATE:      break;
            case TAG_INSTALL:       break;
            case TAG_EXIT:          break;
            case TAG_MOK:           break;
            case TAG_GDISK:         break;
            case TAG_GPTSYNC:       break;
            case TAG_MEMTEST:       break;
            case TAG_HIDDEN:        break;
            case TAG_NETBOOT:       break;
            case TAG_REBOOT:        break;
            case TAG_SHUTDOWN:      break;
            case TAG_RECOVERY_MAC:  break;
            case TAG_RECOVERY_WIN:  break;
            default:             continue;
        } // switch
        ToolTotal++;
    } // for
    if (ToolTotal == 0) {
        #if REFIT_DEBUG > 0
        LogSection = L"INFO: Tool Options:- Skip ... Empty 'showtools' List";
        ALT_LOG(1, LOG_LINE_NORMAL, L"%s", LogSection);
        ALT_LOG(1, LOG_BLANK_LINE_SEP, L"X");
        LOG_MSG("\n");
        LOG_MSG("%s", LogSection);
        LOG_MSG("\n\n");
        #endif

        BREAD_CRUMB(L"%a:  Aa 2 - END:- VOID ... Exit on Empty List", __func__);
        LOG_DECREMENT();
        LOG_SEP(L"X");

        // Early Return
        return;
    }

    #if REFIT_DEBUG > 0
    LogSection = L"Check and Set Items";
    ALT_LOG(1, LOG_LINE_NORMAL, L"%s", LogSection);
    LOG_MSG("\n");
    LOG_MSG("%s:", LogSection);
    #endif

    ToolTotal = 0;
    for (i = 0; i < NUM_TOOLS; i++) {
        switch (GlobalConfig.ShowTools[i]) {
            case TAG_ABOUT:         ToolName = LABEL_ABOUT       ;    break;
            case TAG_SHELL:         ToolName = LABEL_SHELL       ;    break;
            case TAG_BOOTORDER:     ToolName = LABEL_BOOTORDER   ;    break;
            case TAG_CLEAN_NVRAM:   ToolName = LABEL_CLEAN_NVRAM ;    break;
            case TAG_CSR_ROTATE:    ToolName = LABEL_CSR_ROTATE  ;    break;
            case TAG_FIRMWARE:      ToolName = LABEL_FIRMWARE    ;    break;
            case TAG_FWUPDATE:      ToolName = LABEL_FWUPDATE    ;    break;
            case TAG_INSTALL:       ToolName = LABEL_INSTALL     ;    break;
            case TAG_EXIT:          ToolName = LABEL_EXIT        ;    break;
            case TAG_MOK:           ToolName = LABEL_MOK         ;    break;
            case TAG_GDISK:         ToolName = LABEL_GDISK       ;    break;
            case TAG_GPTSYNC:       ToolName = LABEL_GPTSYNC     ;    break;
            case TAG_MEMTEST:       ToolName = LABEL_MEMTEST     ;    break;
            case TAG_HIDDEN:        ToolName = LABEL_HIDDEN      ;    break;
            case TAG_NETBOOT:       ToolName = LABEL_NETBOOT     ;    break;
            case TAG_REBOOT:        ToolName = LABEL_REBOOT      ;    break;
            case TAG_SHUTDOWN:      ToolName = LABEL_SHUTDOWN    ;    break;
            case TAG_RECOVERY_MAC:  ToolName = LABEL_RECOVERY_MAC;    break;
            case TAG_RECOVERY_WIN:  ToolName = LABEL_RECOVERY_WIN;    break;
            default:                                               continue;
        } // switch
        ToolTotal++;

        #if REFIT_DEBUG > 0
        LOG_MSG("%s  - Tool List Item %02d ... ", OffsetNext, ToolTotal);
        #endif

        switch (GlobalConfig.ShowTools[i]) {
            case TAG_CLEAN_NVRAM:
                MenuEntryPreCleanNvram = AllocateZeroPool (
                    sizeof (REFIT_MENU_ENTRY)
                );
                if (MenuEntryPreCleanNvram == NULL) {
                    #if REFIT_DEBUG > 0
                    LogSkipTool (ToolName);
                    #endif
                }
                else {
                    MenuEntryPreCleanNvram->Title = PoolPrint (
                        L"Show '%s' Menu", ToolName
                    );
                    MenuEntryPreCleanNvram->Tag         = TAG_CLEAN_NVRAM;
                    MenuEntryPreCleanNvram->Row         = 1;
                    MenuEntryPreCleanNvram->ShortcutKey = 0;

                    MenuEntryPreCleanNvram->Image = BuiltinIcon (
                        BUILTIN_ICON_TOOL_NVRAMCLEAN
                    );

                    AddMenuEntry (
                        MainMenu,
                        MenuEntryPreCleanNvram
                    );

                    #if REFIT_DEBUG > 0
                    LogAddTool (ToolName);
                    #endif
                }


            break;
            case TAG_SHUTDOWN:
                MenuEntryShutdown = AllocateZeroPool (
                    sizeof (REFIT_MENU_ENTRY)
                );
                if (MenuEntryShutdown == NULL) {
                    #if REFIT_DEBUG > 0
                    LogSkipTool (ToolName);
                    #endif
                }
                else {
                    MenuEntryShutdown->Title       = StrDuplicate (ToolName);
                    MenuEntryShutdown->Tag         = TAG_SHUTDOWN;
                    MenuEntryShutdown->Row         =  1;
                    MenuEntryShutdown->ShortcutKey = 'Z';

                    MenuEntryShutdown->Image = BuiltinIcon (
                        BUILTIN_ICON_FUNC_SHUTDOWN
                    );

                    AddMenuEntry (
                        MainMenu,
                        MenuEntryShutdown
                    );

                    #if REFIT_DEBUG > 0
                    LogAddTool (ToolName);
                    #endif
                }

            break;
            case TAG_REBOOT:
                MenuEntryReset = AllocateZeroPool (
                    sizeof (REFIT_MENU_ENTRY)
                );
                if (MenuEntryReset == NULL) {
                    #if REFIT_DEBUG > 0
                    LogSkipTool (ToolName);
                    #endif
                }
                else {
                    MenuEntryReset->Title       = StrDuplicate (ToolName);
                    MenuEntryReset->Tag         = TAG_REBOOT;
                    MenuEntryReset->Row         = 1;
                    MenuEntryReset->ShortcutKey = 0;

                    MenuEntryReset->Image = BuiltinIcon (
                        BUILTIN_ICON_FUNC_RESET
                    );

                    AddMenuEntry (
                        MainMenu,
                        MenuEntryReset
                    );

                    #if REFIT_DEBUG > 0
                    LogAddTool (ToolName);
                    #endif
                }

            break;
            case TAG_ABOUT:
                MenuEntryAbout = AllocateZeroPool (
                    sizeof (REFIT_MENU_ENTRY)
                );
                if (MenuEntryAbout == NULL) {
                    #if REFIT_DEBUG > 0
                    LogSkipTool (ToolName);
                    #endif
                }
                else {
                    MenuEntryAbout->Title = PoolPrint (
                        L"Show '%s' Menu", ToolName
                    );
                    MenuEntryAbout->Tag         = TAG_ABOUT;
                    MenuEntryAbout->Row         =  1;
                    MenuEntryAbout->ShortcutKey = 'A';

                    MenuEntryAbout->Image = BuiltinIcon (
                        BUILTIN_ICON_FUNC_ABOUT
                    );

                    AddMenuEntry (
                        MainMenu,
                        MenuEntryAbout
                    );

                    #if REFIT_DEBUG > 0
                    LogAddTool (ToolName);
                    #endif
                }

            break;
            case TAG_EXIT:
                MenuEntryExit = AllocateZeroPool (
                    sizeof (REFIT_MENU_ENTRY)
                );
                if (MenuEntryExit == NULL) {
                    #if REFIT_DEBUG > 0
                    LogSkipTool (ToolName);
                    #endif
                }
                else {
                    MenuEntryExit->Title       = StrDuplicate (ToolName);
                    MenuEntryExit->Tag         = TAG_EXIT;
                    MenuEntryExit->Row         = 1;
                    MenuEntryExit->ShortcutKey = 0;

                    MenuEntryExit->Image = BuiltinIcon (
                        BUILTIN_ICON_FUNC_EXIT
                    );

                    AddMenuEntry (
                        MainMenu,
                        MenuEntryExit
                    );

                    #if REFIT_DEBUG > 0
                    LogAddTool (ToolName);
                    #endif
                }

            break;
            case TAG_HIDDEN:
                if (!GlobalConfig.HiddenTags) {
                    #if REFIT_DEBUG > 0
                    ToolStr = PoolPrint (
                        L"Did *NOT* Enable Tool:- '%s'", ToolName
                    );
                    ALT_LOG(1, LOG_THREE_STAR_END, L"%s", ToolStr);
                    LOG_MSG(" * NOTE *     %s", ToolStr);
                    MY_FREE_POOL(ToolStr);
                    #endif
                }
                else {
                    MenuEntryHiddenTags = AllocateZeroPool (
                        sizeof (REFIT_MENU_ENTRY)
                    );
                    if (MenuEntryHiddenTags == NULL) {
                        #if REFIT_DEBUG > 0
                        LogSkipTool (ToolName);
                        #endif
                    }
                    else {
                        MenuEntryHiddenTags->Title = PoolPrint (
                            L"Show '%s' Menu", ToolName
                        );
                        MenuEntryHiddenTags->Tag         = TAG_HIDDEN;
                        MenuEntryHiddenTags->Row         = 1;
                        MenuEntryHiddenTags->ShortcutKey = 0;

                        MenuEntryHiddenTags->Image = BuiltinIcon (
                            BUILTIN_ICON_FUNC_HIDDEN
                        );

                        AddMenuEntry (
                            MainMenu,
                            MenuEntryHiddenTags
                        );

                        #if REFIT_DEBUG > 0
                        LogAddTool (ToolName);
                        #endif
                    }
                }

            break;
            case TAG_FIRMWARE:
                ItemBuffer = 0;

                if (EfivarGetRaw (
                    &GlobalGuid, L"OsIndicationsSupported",
                    &ItemBuffer, NULL
                ) != EFI_SUCCESS) {
                    #if REFIT_DEBUG > 0
                    ToolStr = PoolPrint (
                        L"Did *NOT* Enable Tool:- '%s' ... 'OsIndicationsSupported' Flag Was *NOT* Found",
                        ToolName
                    );
                    ALT_LOG(1, LOG_THREE_STAR_END, L"%s", ToolStr);
                    LOG_MSG(" * NOTE *     %s", ToolStr);
                    MY_FREE_POOL(ToolStr);
                    #endif
                }
                else {
                    osind = *(UINT64 *) ItemBuffer;
                    if (osind & EFI_OS_INDICATIONS_BOOT_TO_FW_UI) {
                        MenuEntryFirmware = AllocateZeroPool (
                            sizeof (REFIT_MENU_ENTRY)
                        );
                        if (MenuEntryFirmware == NULL) {
                            #if REFIT_DEBUG > 0
                            LogSkipTool (ToolName);
                            #endif
                        }
                        else {
                            MenuEntryFirmware->Title       = StrDuplicate (ToolName);
                            MenuEntryFirmware->Tag         = TAG_FIRMWARE;
                            MenuEntryFirmware->Row         = 1;
                            MenuEntryFirmware->ShortcutKey = 0;

                            MenuEntryFirmware->Image = BuiltinIcon (
                                BUILTIN_ICON_FUNC_FIRMWARE
                            );

                            AddMenuEntry (
                                MainMenu,
                                MenuEntryFirmware
                            );

                            #if REFIT_DEBUG > 0
                            LogAddTool (ToolName);
                            #endif
                        }
                    }
                    else {
                        #if REFIT_DEBUG > 0
                        ToolStr = PoolPrint (
                            L"Could *NOT* Find Tool:- '%s'", ToolName
                        );
                        ALT_LOG(1, LOG_THREE_STAR_END, L"%s", ToolStr);
                        LOG_MSG("*_ WARN _*    %s", ToolStr);
                        MY_FREE_POOL(ToolStr);
                        #endif
                    }
                    MY_FREE_POOL(ItemBuffer);
                }

            break;
            case TAG_SHELL:
                MenuEntryPreShellEFI = AllocateZeroPool (
                    sizeof (REFIT_MENU_ENTRY)
                );
                if (MenuEntryPreShellEFI == NULL) {
                    #if REFIT_DEBUG > 0
                    LogSkipTool (ToolName);
                    #endif
                }
                else {
                    MenuEntryPreShellEFI->Title = PoolPrint (
                        L"Show '%s' Menu", ToolName
                    );
                    MenuEntryPreShellEFI->Tag         = TAG_SHELL;
                    MenuEntryPreShellEFI->Row         = 1;
                    MenuEntryPreShellEFI->ShortcutKey = 0;

                    MenuEntryPreShellEFI->Image = BuiltinIcon (
                        BUILTIN_ICON_TOOL_SHELL
                    );

                    AddMenuEntry (
                        MainMenu,
                        MenuEntryPreShellEFI
                    );

                    #if REFIT_DEBUG > 0
                    LogAddTool (ToolName);
                    #endif
                }

            break;
            case TAG_GPTSYNC:
                MenuEntryPreGPTSync = AllocateZeroPool (
                    sizeof (REFIT_MENU_ENTRY)
                );
                if (MenuEntryPreGPTSync == NULL) {
                    #if REFIT_DEBUG > 0
                    LogSkipTool (ToolName);
                    #endif
                }
                else {
                    MenuEntryPreGPTSync->Title = PoolPrint (
                        L"Show '%s' Menu", ToolName
                    );
                    MenuEntryPreGPTSync->Tag         = TAG_GPTSYNC;
                    MenuEntryPreGPTSync->Row         = 1;
                    MenuEntryPreGPTSync->ShortcutKey = 0;

                    MenuEntryPreGPTSync->Image = BuiltinIcon (
                        BUILTIN_ICON_TOOL_PART
                    );

                    AddMenuEntry (
                        MainMenu,
                        MenuEntryPreGPTSync
                    );

                    #if REFIT_DEBUG > 0
                    LogAddTool (ToolName);
                    #endif
                }

            break;
            case TAG_GDISK:
                MenuEntryPreGDiskTool = AllocateZeroPool (
                    sizeof (REFIT_MENU_ENTRY)
                );
                if (MenuEntryPreGDiskTool == NULL) {
                    #if REFIT_DEBUG > 0
                    LogSkipTool (ToolName);
                    #endif
                }
                else {
                    MenuEntryPreGDiskTool->Title = PoolPrint (
                        L"Show '%s' Menu", ToolName
                    );
                    MenuEntryPreGDiskTool->Tag         = TAG_GDISK;
                    MenuEntryPreGDiskTool->Row         = 1;
                    MenuEntryPreGDiskTool->ShortcutKey = 0;

                    MenuEntryPreGDiskTool->Image = BuiltinIcon (
                        BUILTIN_ICON_TOOL_PART
                    );

                    AddMenuEntry (
                        MainMenu,
                        MenuEntryPreGDiskTool
                    );

                    #if REFIT_DEBUG > 0
                    LogAddTool (ToolName);
                    #endif
                }

            break;
            case TAG_MOK:
                MenuEntryPreMokTool = AllocateZeroPool (
                    sizeof (REFIT_MENU_ENTRY)
                );
                if (MenuEntryPreMokTool == NULL) {
                    #if REFIT_DEBUG > 0
                    LogSkipTool (ToolName);
                    #endif
                }
                else {
                    MenuEntryPreMokTool->Title = PoolPrint (
                        L"Show '%s' Menu", ToolName
                    );
                    MenuEntryPreMokTool->Tag         = TAG_MOK;
                    MenuEntryPreMokTool->Row         = 1;
                    MenuEntryPreMokTool->ShortcutKey = 0;

                    MenuEntryPreMokTool->Image = BuiltinIcon (
                        BUILTIN_ICON_TOOL_MOK
                    );

                    AddMenuEntry (
                        MainMenu,
                        MenuEntryPreMokTool
                    );

                    #if REFIT_DEBUG > 0
                    LogAddTool (ToolName);
                    #endif
                }

            break;
            case TAG_FWUPDATE:
                MenuEntryPreFwUpdateTool = AllocateZeroPool (
                    sizeof (REFIT_MENU_ENTRY)
                );
                if (MenuEntryPreFwUpdateTool == NULL) {
                    #if REFIT_DEBUG > 0
                    LogSkipTool (ToolName);
                    #endif
                }
                else {
                    MenuEntryPreFwUpdateTool->Title = PoolPrint (
                        L"Show '%s' Menu", ToolName
                    );
                    MenuEntryPreFwUpdateTool->Tag         = TAG_FWUPDATE;
                    MenuEntryPreFwUpdateTool->Row         = 1;
                    MenuEntryPreFwUpdateTool->ShortcutKey = 0;

                    MenuEntryPreFwUpdateTool->Image = BuiltinIcon (
                        BUILTIN_ICON_TOOL_FWUPDATE
                    );

                    AddMenuEntry (
                        MainMenu,
                        MenuEntryPreFwUpdateTool
                    );

                    #if REFIT_DEBUG > 0
                    LogAddTool (ToolName);
                    #endif
                }

            break;
            case TAG_NETBOOT:
                MenuEntryPreNetBoot = AllocateZeroPool (
                    sizeof (REFIT_MENU_ENTRY)
                );
                if (MenuEntryPreNetBoot == NULL) {
                    #if REFIT_DEBUG > 0
                    LogSkipTool (ToolName);
                    #endif
                }
                else {
                    MenuEntryPreNetBoot->Title = PoolPrint (
                        L"Show '%s' Menu", ToolName
                    );
                    MenuEntryPreNetBoot->Tag         = TAG_NETBOOT;
                    MenuEntryPreNetBoot->Row         = 1;
                    MenuEntryPreNetBoot->ShortcutKey = 0;

                    MenuEntryPreNetBoot->Image = BuiltinIcon (
                        BUILTIN_ICON_TOOL_FWUPDATE
                    );

                    AddMenuEntry (MainMenu, MenuEntryPreNetBoot);

                    #if REFIT_DEBUG > 0
                    LogAddTool (ToolName);
                    #endif
                }

            break;
            case TAG_RECOVERY_MAC:
                MenuEntryPreRecoveryMac = AllocateZeroPool (
                    sizeof (REFIT_MENU_ENTRY)
                );
                if (MenuEntryPreRecoveryMac == NULL) {
                    #if REFIT_DEBUG > 0
                    LogSkipTool (ToolName);
                    #endif
                }
                else {
                    MenuEntryPreRecoveryMac->Title = PoolPrint (
                        L"Show '%s' Menu", ToolName
                    );
                    MenuEntryPreRecoveryMac->Tag         = TAG_RECOVERY_MAC;
                    MenuEntryPreRecoveryMac->Row         = 1;
                    MenuEntryPreRecoveryMac->ShortcutKey = 0;

                    MenuEntryPreRecoveryMac->Image = BuiltinIcon (
                        BUILTIN_ICON_TOOL_APPLE_RESCUE
                    );

                    AddMenuEntry (
                        MainMenu,
                        MenuEntryPreRecoveryMac
                    );

                    #if REFIT_DEBUG > 0
                    LogAddTool (ToolName);
                    #endif
                }

            break;
            case TAG_RECOVERY_WIN:
                MenuEntryPreRecoveryWin = AllocateZeroPool (
                    sizeof (REFIT_MENU_ENTRY)
                );
                if (MenuEntryPreRecoveryWin == NULL) {
                    #if REFIT_DEBUG > 0
                    LogSkipTool (ToolName);
                    #endif
                }
                else {
                    MenuEntryPreRecoveryWin->Title = PoolPrint (
                        L"Show '%s' Menu", ToolName
                    );
                    MenuEntryPreRecoveryWin->Tag         = TAG_RECOVERY_WIN;
                    MenuEntryPreRecoveryWin->Row         = 1;
                    MenuEntryPreRecoveryWin->ShortcutKey = 0;

                    MenuEntryPreRecoveryWin->Image = BuiltinIcon (
                        BUILTIN_ICON_TOOL_WINDOWS_RESCUE
                    );

                    AddMenuEntry (
                        MainMenu,
                        MenuEntryPreRecoveryWin
                    );

                    #if REFIT_DEBUG > 0
                    LogAddTool (ToolName);
                    #endif
                }

            break;
            case TAG_CSR_ROTATE:
                if (!AppleFirmware && !HasMacOS) {
                    VetCSR();

                    MY_FREE_POOL(gCsrStatus);
                    gCsrStatus = StrDuplicate (
                        L"Incompatible Setup"
                    );
                    Status = EFI_UNSUPPORTED;
                }
                else if (GlobalConfig.CsrValues != NULL) {
                    #if REFIT_DEBUG > 0
                    MY_MUTELOGGER_SET;
                    #endif
                    // Only attempt to enable if CSR Values are set
                    // Sets 'gCsrStatus' and returns a Status Code based on outcome
                    Status = GetCsrStatus (
                        &CsrValue
                    );
                    if (!EFI_ERROR(Status)) {
                        if (GlobalConfig.DynamicCSR == -1) {
                            MY_FREE_POOL(gCsrStatus);
                            gCsrStatus = StrDuplicate (
                                L"Dynamic SIP/SSV Disable"
                            );
                        }
                        else {
                            if (GlobalConfig.DynamicCSR == 1) {
                                MY_FREE_POOL(gCsrStatus);
                                gCsrStatus = StrDuplicate (
                                    L"Dynamic SIP/SSV Enable"
                                );
                            }
                        }
                    }
                    #if REFIT_DEBUG > 0
                    MY_MUTELOGGER_OFF;
                    #endif
                }
                else {
                    // Sets 'gCsrStatus' and always returns 'EFI_NOT_READY'
                    Status = FlagNoCSR();
                }

                if (EFI_ERROR(Status)) {
                    #if REFIT_DEBUG > 0
                    ToolStr = PoolPrint (
                        L"Did *NOT* Enable Tool:- '%s' ... %r (%s)",
                        ToolName, Status, gCsrStatus
                    );
                    ALT_LOG(1, LOG_THREE_STAR_END, L"%s", ToolStr);
                    LOG_MSG(" * NOTE *     %s", ToolStr);
                    MY_FREE_POOL(ToolStr);
                    #endif

                    break;
                }

                MenuEntryRotateCSR = AllocateZeroPool (
                    sizeof (REFIT_MENU_ENTRY)
                );
                if (MenuEntryRotateCSR == NULL) {
                    BREAD_CRUMB(L"%a:  C - END:- VOID ... Resource Exhaution!", __func__);
                    LOG_DECREMENT();
                    LOG_SEP(L"X");
                    return;
                }

                MenuEntryRotateCSR->Title = PoolPrint (
                    L"Show '%s' Menu", ToolName
                );
                MenuEntryRotateCSR->Tag         = TAG_CSR_ROTATE;
                MenuEntryRotateCSR->Row         = 1;
                MenuEntryRotateCSR->ShortcutKey = 0;

                MenuEntryRotateCSR->Image = BuiltinIcon (
                    BUILTIN_ICON_FUNC_CSR_ROTATE
                );

                AddMenuEntry (
                    MainMenu,
                    MenuEntryRotateCSR
                );

                #if REFIT_DEBUG > 0
                LogAddTool (ToolName);
                #endif

            break;
            case TAG_INSTALL:
                MenuEntryInstall = AllocateZeroPool (
                    sizeof (REFIT_MENU_ENTRY)
                );
                if (MenuEntryInstall == NULL) {
                    BREAD_CRUMB(L"%a:  C - END:- VOID ... Resource Exhaution!", __func__);
                    LOG_DECREMENT();
                    LOG_SEP(L"X");
                    return;
                }

                MenuEntryInstall->Title       = StrDuplicate (ToolName);
                MenuEntryInstall->Tag         = TAG_INSTALL;
                MenuEntryInstall->Row         = 1;
                MenuEntryInstall->ShortcutKey = 0;

                MenuEntryInstall->Image = BuiltinIcon (
                    BUILTIN_ICON_FUNC_INSTALL
                );

                AddMenuEntry (MainMenu, MenuEntryInstall);

                #if REFIT_DEBUG > 0
                LogAddTool (ToolName);
                #endif

            break;
            case TAG_BOOTORDER:
                MenuEntryBootOrder = AllocateZeroPool (
                    sizeof (REFIT_MENU_ENTRY)
                );
                if (MenuEntryBootOrder == NULL) {
                    BREAD_CRUMB(L"%a:  C - END:- VOID ... Resource Exhaution!", __func__);
                    LOG_DECREMENT();
                    LOG_SEP(L"X");
                    return;
                }

                MenuEntryBootOrder->Title = PoolPrint (
                    L"Show '%s' Menu", ToolName
                );
                MenuEntryBootOrder->Tag         = TAG_BOOTORDER;
                MenuEntryBootOrder->Row         = 1;
                MenuEntryBootOrder->ShortcutKey = 0;

                MenuEntryBootOrder->Image = BuiltinIcon (
                    BUILTIN_ICON_FUNC_BOOTORDER
                );

                AddMenuEntry (MainMenu, MenuEntryBootOrder);

                #if REFIT_DEBUG > 0
                LogAddTool (ToolName);
                #endif

            break;
            case TAG_MEMTEST:
                MenuEntryPreMemTest = AllocateZeroPool (
                    sizeof (REFIT_MENU_ENTRY)
                );
                if (MenuEntryPreMemTest == NULL) {
                    #if REFIT_DEBUG > 0
                    LogSkipTool (ToolName);
                    #endif
                }
                else {
                    MenuEntryPreMemTest->Title = PoolPrint (
                        L"Show '%s' Menu", ToolName
                    );
                    MenuEntryPreMemTest->Tag         = TAG_MEMTEST;
                    MenuEntryPreMemTest->Row         = 1;
                    MenuEntryPreMemTest->ShortcutKey = 0;

                    MenuEntryPreMemTest->Image = BuiltinIcon (
                        BUILTIN_ICON_TOOL_MEMTEST
                    );

                    AddMenuEntry (MainMenu, MenuEntryPreMemTest);

                    #if REFIT_DEBUG > 0
                    LogAddTool (ToolName);
                    #endif
                }

            break;
        } // switch
    } // for

    #if REFIT_DEBUG > 0
    ToolStr = PoolPrint (
        L"Processed %d Tool List Item%s",
        ToolTotal,
        (ToolTotal == 1) ? L"" : L"s"
    );
    ALT_LOG(1, LOG_STAR_HEAD_SEPX, L"%s", ToolStr);
    ALT_LOG(1, LOG_BLANK_LINE_SEP, L"%s", ToolStr);
    LOG_MSG("\n\n");
    LOG_MSG("INFO: %s", ToolStr);
    LOG_MSG("\n\n");
    #endif

    BREAD_CRUMB(L"%a:  B - END:- VOID", __func__);
    LOG_DECREMENT();
    LOG_SEP(L"X");
} // VOID ScanForTools

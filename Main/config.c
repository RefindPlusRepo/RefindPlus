/*
 * Main/config.c
 * Configuration file functions
 *
 * Copyright (c) 2006 Christoph Pfisterer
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
 * License (GPL) version 3 (GPLv3) or (at your option) any later version.
 *
 */
/**
** Modified for RefindPlus
** Copyright (c) 2020-2026 Dayo Akanji (sf.net/u/dakanji/profile)
** Portions Copyright (c) 2021 Joe van Tunen (joevt@shaw.ca)
**
** Modifications distributed under the preceding terms.
**/

#include "global.h"
#include "lib.h"
#include "icns.h"
#include "menu.h"
#include "scan.h"
#include "apple.h"
#include "config.h"
#include "screenmgt.h"
#include "mystrings.h"
#include "../mok/mok.h"
#include "../include/refit_call_wrapper.h"

#define LINUX_OPTIONS_FILENAMES \
L"refindplus_linux.conf,refindplus-linux.conf,\
refind_linux.conf,refind-linux.conf"

#define ENCODING_ISO8859_1                  (0)
#define ENCODING_UTF8                       (1)
#define ENCODING_UTF16_LE                   (2)

#define LAST_MINUTE                      (1439) /* Last minute of a day */

INTN                   LogLevelConfig  =     0;
INTN                   InputSnapshots  =     0;

UINTN                  TotalEntryCount =     0;
UINTN                  ValidEntryCount =     0;

BOOLEAN                OuterLoop       =  TRUE;
BOOLEAN                SetShowTools    = FALSE;
BOOLEAN                ManualInclude   = FALSE;
BOOLEAN                ForceTextOnly   = FALSE;
BOOLEAN                BaseRescanDXE   = FALSE;
BOOLEAN                UserDefinedRez  = FALSE;


#if REFIT_DEBUG > 0
BOOLEAN                FoundFontImage  =  TRUE;
#endif

// Control Forensic Logging
#if REFIT_DEBUG > 1
    BOOLEAN            ForensicLogging =  TRUE;
#else
    BOOLEAN            ForensicLogging = FALSE;
#endif

#define E_S(x, y) GlobalConfig.ShowTools[y] = x
#define C_S(x, y) GlobalConfig.ShowTools[y] == x

#define SKIP_SCAN(x) MergeUniqueItems (&GlobalConfig.DontScanFiles, x, L',')

#if REFIT_DEBUG > 0
static
BOOLEAN LogUpdate (
    CHAR16   *TokenName,
    BOOLEAN   MuteFlagOn,
    BOOLEAN   UseTypeReset
) {
    if (MuteFlagOn) MuteLogger = FALSE;
    if (UseTypeReset) {
        LOG_MSG("%s  - Reset:- '%s'", OffsetNext, TokenName);
    }
    else {
        LOG_MSG("%s ** Avoid:- '%s'", OffsetNext, TokenName);
    }
    if (MuteFlagOn) MuteLogger = TRUE;

    return TRUE;
} // static BOOLEAN LogUpdate()
#endif

// Sets GlobalConfig.LinuxMatchPatterns based on the input comma-delimited set
// of prefixes. An asterisk ("*") is added to each of the input prefixes and
// GlobalConfig.LinuxMatchPatterns is set to the resulting comma-delimited
// string.
static
VOID SetLinuxMatchPatterns (
    CHAR16 *Prefixes
) {
    UINTN   i;
    CHAR16 *Pattern;
    CHAR16 *PatternSet;

    i = 0;
    PatternSet = NULL;
    while (1) {
        Pattern = FindCommaDelimited (
            Prefixes, i++
        );
        if (Pattern == NULL) break;

        MergeStrings (&Pattern, L"*", 0);
        MergeStrings (&PatternSet, Pattern, L',');
        MY_FREE_POOL(Pattern);
    } // while {Infinite}

    MY_FREE_POOL(GlobalConfig.LinuxMatchPatterns);
    GlobalConfig.LinuxMatchPatterns = PatternSet;
} // static VOID SetLinuxMatchPatterns()

static
VOID SyncLinuxPrefixes (VOID) {
    if (GlobalConfig.LinuxPrefixes == NULL) {
        GlobalConfig.LinuxPrefixes = StrDuplicate (
            LINUX_PREFIXES
        );
    }
    else {
        MergeUniqueItems (
            &GlobalConfig.LinuxPrefixes,
            LINUX_PREFIXES, L','
        );
    }

    SetLinuxMatchPatterns (
        GlobalConfig.LinuxPrefixes
    );
} // static VOID SyncLinuxPrefixes()

static
VOID SyncToolPaths (VOID) {
    MY_FREE_POOL(GlobalConfig.ToolLocations);

    GlobalConfig.ToolLocations = StrDuplicate (
        SelfToolPath
    );

    MergeUniqueItems (
        &GlobalConfig.ToolLocations,
        TOOL_LOCATIONS, L','
    );
} // static VOID SyncToolPaths()

static
VOID SyncAlsoScan (VOID) {
    if (GlobalConfig.AlsoScan == NULL) {
        GlobalConfig.AlsoScan = StrDuplicate (
            ALSO_SCAN_DIRS
        );
    }
    else {
        MergeUniqueItems (
            &GlobalConfig.AlsoScan,
            ALSO_SCAN_DIRS, L','
        );
    }
} // static VOID SyncAlsoScan()

static
VOID SyncDontScanDirs (VOID) {
    CHAR16 *GuidString;


    if (SelfVolume  == NULL ||
        SelfDirPath == NULL
    ) {
        return;
    }

    if (GuidsAreEqual (
            &(SelfVolume->PartGuid),
            &GuidNull
        )
    ) {
        return;
    }

    GuidString = GuidAsString (
        &(SelfVolume->PartGuid)
    );
    if (GuidString == NULL) {
        return;
    }

    if (GlobalConfig.DontScanDirs == NULL) {
        GlobalConfig.DontScanDirs = StrDuplicate (
            GuidString
        );
    }
    else {
        MergeStrings (
            &GlobalConfig.DontScanDirs,
            GuidString, L','
        );
    }
    MY_FREE_POOL(GuidString);

    MergeStrings (
        &GlobalConfig.DontScanDirs,
        SelfDirPath, L':'
    );
} // static VOID SyncDontScanDirs()

static
VOID SyncDontScanFiles (VOID) {
    if (GlobalConfig.DontScanFiles != NULL) {
        SKIP_SCAN(DONT_SCAN_FILES);
    }
    else {
        GlobalConfig.DontScanFiles = StrDuplicate (
            DONT_SCAN_FILES
        );
    }
    SKIP_SCAN(SP_FILES);


    // Handle MEMTEST_FILES in 'ScanLoaderDir'
    //   to accomodate fallback loaders.
    SKIP_SCAN(MOK_FILES                        );
    SKIP_SCAN(SHELL_FILES                      );
    SKIP_SCAN(GDISK_FILES                      );
    SKIP_SCAN(GPTSYNC_FILES                    );
    SKIP_SCAN(NETBOOT_FILES                    );
    SKIP_SCAN(FWUPDATE_FILES                   );
    SKIP_SCAN(NVRAMCLEAN_FILES                 );
    SKIP_SCAN(GlobalConfig.MacOSRecoveryFiles  );
    SKIP_SCAN(GlobalConfig.WindowsRecoveryFiles);
} // static VOID SyncDontScanFiles()

static
VOID SyncShowTools (VOID) {
    if (SetShowTools) {
        SetShowTools = FALSE;
    }
    else {
        E_S(TAG_ABOUT,              0);
        E_S(TAG_HIDDEN,             1);
        E_S(TAG_CSR_ROTATE,         2);
        E_S(TAG_BOOTORDER,          3);
        E_S(TAG_SHUTDOWN,           4);
        GlobalConfig.HiddenTags = TRUE;
    }
} // static VOID SyncShowTools()

// Returns FALSE if *p points to the end of a token, TRUE otherwise.
// Also modifies *p **IF** the first and second characters are both
// quotes ('"'); it deletes one of them.
static
BOOLEAN KeepReading (
    IN OUT CHAR16  *InString,
    IN OUT BOOLEAN *IsQuoted
) {
    CHAR16  *Temp;
    UINTN    DestSize;
    BOOLEAN  MoreToRead;


    // Check if pointers are NULL or if the string pointed to by 'InString' is empty
    if ( IsQuoted == NULL ||
         InString == NULL ||
        *InString == L'\0'
    ) {
        return FALSE;
    }

    MoreToRead = (
        *IsQuoted || (
            *InString != ' '  &&
            *InString != '\t' &&
            *InString != '='  &&
            *InString != '#'  &&
            *InString != ','
        )
    );

    if (*InString == L'"') {
        if (InString[1] != L'"') {
            *IsQuoted  = !(*IsQuoted);
            MoreToRead = FALSE;
        }
        else {
            Temp = StrDuplicate (
                &InString[1]
            );
            if (Temp != NULL) {
                DestSize = StrSize (
                    InString
                ) / sizeof (CHAR16);
                StrCpyS (
                    InString,
                    DestSize,
                    Temp
                );
                MY_FREE_POOL(Temp);
            }
            MoreToRead = TRUE;
        }
    } // if first character is a quote

    return MoreToRead;
} // static BOOLEAN KeepReading()

// Handle a parameter with a single integer argument (signed)
static
VOID HandleSignedInt (
    IN  CHAR16 **TokenList,
    IN  UINTN    TokenCount,
    OUT INTN    *Value
) {
    if (TokenCount == 2) {
        *Value = (TokenList[1][0] == '-')
            ? Atoi(TokenList[1]+1) * -1
            : Atoi(TokenList[1]);
    }
} // static VOID HandleSignedInt()

// Parse row offset without large input overflow.
// Sets default value of zero on invalid input.
static
VOID HandleTuneInput (
    IN CHAR16 *Token,
    OUT INTN  *Value
) {
    BOOLEAN Negative;
    UINTN   Magnitude;
    UINTN   Digit;
    UINTN   Limit;


    Negative = (*Token == L'-');
    if (*Token == L'-' || *Token == L'+') {
        Token++;
    }
    if (*Token == L'\0') {
        *Value = 0;
        return;
    }

    Magnitude = 0;
    Limit = (~(UINTN) 0) >> 1;
    while (*Token != L'\0') {
        if (*Token < L'0' || *Token > L'9') {
            *Value = 0;
            return;
        }

        Digit = *Token++ - L'0';
        Magnitude = (
            Magnitude <= (Limit - Digit) / 10
        ) ? Magnitude * 10 + Digit : Limit;
    }

    *Value = (
        Negative
    ) ? (INTN) Magnitude : -(INTN) Magnitude;
} // static VOID HandleTuneInput()

// Handle a parameter with a single integer argument (unsigned)
static
VOID HandleUnsignedInt (
    IN  CHAR16 **TokenList,
    IN  UINTN    TokenCount,
    OUT UINTN   *Value
) {
    if (TokenCount == 2) {
        *Value = Atoi(TokenList[1]);
    }
} // static VOID HandleUnsignedInt()

// Handle a parameter with a single string argument
static
VOID HandleString (
    IN  CHAR16  **TokenList,
    IN  UINTN     TokenCount,
    OUT CHAR16  **Target
) {
    // 'Target' cannot be NULL
    // '*Target' can be NULL
    if (Target == NULL || TokenCount != 2) {
        return;
    }

    MY_FREE_POOL(*Target);
    *Target = StrDuplicate (
        TokenList[1]
    );
} // static VOID HandleString()

// Handle a parameter with a series of string arguments, to replace or be added
// to a comma-delimited list. Passes each token through the CleanUpPathNameSlashes()
// function to ensure consistency in subsequent comparisons of filenames. If the
// first non-keyword token is "+", the list is added to the existing target
// string; otherwise, the tokens replace the current string.
static
VOID HandleStrings (
    IN  CHAR16 **TokenList,
    IN  UINTN    TokenCount,
    OUT CHAR16 **Target
) {
    UINTN   i;
    BOOLEAN AddMode;


    // 'Target' cannot be NULL
    // '*Target' can be NULL
    if (Target == NULL) {
        return;
    }

    if (TokenCount > 2 &&
        MyStriCmp (
            TokenList[1], L"+"
        )
    ) {
        AddMode = TRUE;
    }
    else {
        AddMode = FALSE;
        MY_FREE_POOL(*Target);
    }

    for (i = 1; i < TokenCount; i++) {
        if ((i != 1) || !AddMode) {
            CleanUpPathNameSlashes (
                TokenList[i]
            );
            MergeStrings (
                Target,
                TokenList[i], L','
            );
        }
    }
} // static VOID HandleStrings()

// Handle a parameter with a series of hexadecimal arguments, to replace or be
// added to a linked list of UINT32 values. Items with non-hexadecimal values
// or values that exceed "MaxValue" are discarded. If the first non-keyword
// token is "+", the new list is added to the existing target;
// otherwise, interpreted tokens replace the current target.
static
VOID HandleHexes (
    IN  CHAR16       **TokenList,
    IN  UINTN          TokenCount,
    IN  UINTN          MaxValue,
    OUT UINT32_LIST  **Target
) {
    UINTN        i;
    UINTN        InputIndex;
    UINT32       Value;
    UINT32_LIST *EndOfList;
    UINT32_LIST *NewEntry;


    if (TokenCount > 2 &&
        MyStriCmp (
            TokenList[1], L"+"
        )
    ) {
        InputIndex = 2;
        EndOfList  = *Target;
        while (
            EndOfList       != NULL &&
            EndOfList->Next != NULL
        ) {
            EndOfList = EndOfList->Next;
        }
    }
    else {
        InputIndex =           1;
        EndOfList  =        NULL;
        EraseUint32List (Target);
    }

    for (i = InputIndex; i < TokenCount; i++) {
        if (!IsValidHex (TokenList[i])) {
            continue;
        }

        Value = (UINT32) StrToHex (
            TokenList[i], 0, 8
        );
        if (Value > MaxValue) {
            continue;
        }

        NewEntry = AllocatePool (
            sizeof (UINT32_LIST)
        );
        if (NewEntry == NULL) {
            return;
        }

        NewEntry->Value = Value;
        NewEntry->Next  =  NULL;

        if (EndOfList == NULL) {
            EndOfList = NewEntry;
            *Target   = NewEntry;
        }
        else {
            EndOfList->Next = NewEntry;
            EndOfList       = NewEntry;
        }
    } // for
} // static VOID HandleHexes()

// Convert TimeString (in "HH:MM" format) to a pure-minute format.
// Values should be in the range between 0 (for 00:00, or midnight)
// and 1439 (for 23:59; aka LAST_MINUTE) inclusive.
// Any value outside this range is a specification error.
// Input value as number without a colon is returned in "UINTN" form.
static
UINTN HandleTime (
    IN CHAR16 *TimeString
) {
    UINTN i;
    UINTN Hour;
    UINTN Minute;
    UINTN TimeLength;
    UINTN TimeMinutes;


    TimeLength = StrLen (TimeString);
    i = Hour = Minute = 0;

    while (i < TimeLength) {
        if (TimeString[i] == L':') {
            Hour = Minute;
            Minute = 0;
        }

        if (TimeString[i] >= L'0' &&
            TimeString[i] <= L'9'
        ) {
            Minute *= 10;
            Minute += (TimeString[i] - L'0');
        }

        i += 1;
    } // while

    TimeMinutes =  (Hour == 0)
        ? Minute : (Hour * 60) + Minute;

    return TimeMinutes;
} // static UINTN HandleTime()

static
BOOLEAN HandleBoolean (
    IN CHAR16 **TokenList,
    IN UINTN    TokenCount
) {
    // Returns 'TRUE' without explicit 'FALSE'
    BOOLEAN BoolVal = (
        TokenCount >= 2 &&
        (
            MyStriCmp (TokenList[1], L"false") ||
            MyStriCmp (TokenList[1], L"off"  ) ||
            MyStriCmp (TokenList[1], L"0"    )
        )
    ) ? FALSE : TRUE;


    return BoolVal;
} // static BOOLEAN HandleBoolean()

// Sets the default boot loader *IF* the current time is within the
// bounds defined by the third and fourth tokens in the TokenList.
static
VOID SetDefaultByTime (
    IN  CHAR16 **TokenList,
    OUT CHAR16 **Default
) {
    EFI_STATUS            Status;
    UINTN                 StartTime;
    UINTN                 EndTime;
    UINTN                 Now;
    CHAR16               *MsgStr;
    EFI_TIME              CurrentTime;
    BOOLEAN               SetIt;


    StartTime = HandleTime (TokenList[2]);
    EndTime   = HandleTime (TokenList[3]);

    if (StartTime <= LAST_MINUTE &&
        EndTime   <= LAST_MINUTE
    ) {
        Status = REFIT_CALL_2_WRAPPER(
            gRT->GetTime,
            &CurrentTime, NULL
        );
        if (EFI_ERROR(Status)) {
            return;
        }

        Now = CurrentTime.Hour * 60 + CurrentTime.Minute;
        if (Now > LAST_MINUTE) {
            // Should not happen ... Just being paranoid
            MsgStr = PoolPrint (
                L"ERROR: Impossible System Time:- %d:%d",
                CurrentTime.Hour, CurrentTime.Minute
            );

            #if REFIT_DEBUG > 0
            LOG_MSG("  - %s", MsgStr);
            LOG_MSG("\n");
            #endif

            Print (L"%s\n", MsgStr);
            MY_FREE_POOL(MsgStr);

            // Early Return
            return;
        }

        SetIt = FALSE;
        if (StartTime < EndTime) {
            // Time range does NOT cross midnight
            if (Now >= StartTime &&
                Now <= EndTime
            ) {
                SetIt = TRUE;
            }
        }
        else {
            // Time range DOES cross midnight
            if (Now >= StartTime ||
                Now <= EndTime
            ) {
                SetIt = TRUE;
            }
        }

        if (SetIt) {
            MY_FREE_POOL(*Default);
            *Default = StrDuplicate (
                TokenList[1]
            );
        }
    } // if StartTime <= LAST_MINUTE
} // static VOID SetDefaultByTime()

// Determine volume associated with stanza
// Return 'NULL' if stanza is disabled
static
BOOLEAN GetIsDisabled (
    REFIT_FILE   *File
) {
    UINTN         SubMenus;
    UINTN         NumToken;
    CHAR8        *FilePtr08;
    CHAR16       *FilePtr16;
    CHAR16      **TokenList;
    BOOLEAN       IsExitLoop;
    BOOLEAN       IsDisabled;


    SubMenus   =     0;
    IsExitLoop = FALSE;
    IsDisabled = FALSE;

    // Store original TokenLine pointers
    FilePtr08 = File->Current08Ptr;
    FilePtr16 = File->Current16Ptr;

    while (1) {
        NumToken = ReadTokenLine (
            File, &TokenList
        );
        if (NumToken == 0) {
            IsExitLoop = TRUE;
        }
        else if (MyStriCmp (TokenList[0], L"disabled")) {
            IsDisabled = TRUE;
        }
        else if (MyStriCmp (TokenList[0], L"submenuentry")) {
            SubMenus += 1;
        }
        else {
            if (MyStriCmp (TokenList[0], L"}")) {
                if (SubMenus < 1) {
                    IsExitLoop = TRUE;
                }
                else {
                    SubMenus -= 1;
                }
            }
        }

        FreeTokenLine (
            &TokenList,
            &NumToken
        );

        if (IsExitLoop) break;
    } // while {Infinite}

    if (!IsDisabled) {
        // Restore original TokenLine pointers
        // Continues in Caller with original line
        // Continues from current line if disabled
        File->Current08Ptr = FilePtr08;
        File->Current16Ptr = FilePtr16;
    }

    return IsDisabled;
} // static BOOLEAN GetIsDisabled()

// Determine volume associated with stanza
// Return 'NULL' if stanza is disabled
static
REFIT_VOLUME * GetStanzaVolume (
    REFIT_FILE   *File,
    REFIT_VOLUME *Volume
) {
    #if REFIT_DEBUG > 0
    CHAR16         *TmpStore;
    #endif

    UINTN           SubMenus;
    UINTN           NumToken;
    CHAR8          *FilePtr08;
    CHAR16         *FilePtr16;
    CHAR16        **TokenList;
    BOOLEAN         IsExitLoop;
    BOOLEAN         IsDisabled;
    BOOLEAN         IsContinue;
    BOOLEAN         CheckedVolume;
    REFIT_VOLUME   *SubjectVolume;
    REFIT_VOLUME   *PreviousVolume;


    SubMenus      =      0;
    IsExitLoop    =  FALSE;
    IsDisabled    =  FALSE;
    CheckedVolume =  FALSE;
    SubjectVolume = Volume;

    // Store original TokenLine pointers
    FilePtr08 = File->Current08Ptr;
    FilePtr16 = File->Current16Ptr;

    while (1) {
        IsContinue = FALSE;

        NumToken = ReadTokenLine (
            File, &TokenList
        );
        if (NumToken == 0) {
            IsExitLoop = TRUE;
        }
        else if (MyStriCmp (TokenList[0], L"}")) {
            if (SubMenus < 1) {
                IsExitLoop = TRUE;
            }
            else {
                SubMenus -= 1;
                IsContinue = TRUE;
            }
        }
        else if (MyStriCmp (TokenList[0], L"submenuentry")) {
            SubMenus += 1;
            IsContinue = TRUE;
        }
        else {
            if (IsDisabled || SubMenus > 0) {
                IsContinue = TRUE;
            }
        }

        if (!IsExitLoop &&
            !IsContinue &&
            MyStriCmp (TokenList[0], L"disabled")
        ) {
            IsExitLoop = TRUE;
            IsDisabled = TRUE;
        }

        if (!IsExitLoop &&
            !IsContinue &&
            !MyStriCmp (TokenList[0], L"volume")
        ) {
            IsContinue = TRUE;
        }

        if (IsExitLoop || IsContinue || CheckedVolume) {
            FreeTokenLine (
                &TokenList,
                &NumToken
            );

            if (IsExitLoop) {
                break;
            }

            continue;
        }

        IsDisabled = GetIsDisabled (File);
        if (IsDisabled) {
            FreeTokenLine (
                &TokenList,
                &NumToken
            );

            break;
        }

        #if REFIT_DEBUG > 0
        ALT_LOG(1, LOG_THREE_STAR_MID, L"Handle Token:- 'volume'");
        #endif

        // Stash last known good volume object
        PreviousVolume = SubjectVolume;

        // Locate indicated volume object
        CheckedVolume = FindVolume (
            &SubjectVolume,
            TokenList[1]
        );
        if (!CheckedVolume) {
            #if REFIT_DEBUG > 0
            ALT_LOG(1, LOG_THREE_STAR_MID,
                L"Could *NOT* Find Volume Object for '%s'",
                TokenList[1]
            );
            #endif
        }
        else {
            if (SubjectVolume          == NULL ||
                SubjectVolume->RootDir == NULL ||
                !SubjectVolume->IsReadable
            ) {
                #if REFIT_DEBUG > 0
                if (SubjectVolume == NULL) {
                    TmpStore = L"Empty";
                }
                else if (SubjectVolume->RootDir == NULL) {
                    TmpStore = L"Inaccessible";
                }
                else { // !SubjectVolume->IsReadable
                    TmpStore = L"Unreadable";
                }

                ALT_LOG(1, LOG_THREE_STAR_MID,
                    L"Volume Item '%s' is %s ... Adopt Current Fallback:- '%s'",
                    TokenList[1], TmpStore, PreviousVolume->VolName
                );
                #endif

                // Invalid ... Reset to previous working volume
                SubjectVolume = PreviousVolume;
                CheckedVolume = FALSE;
            }
        } // if/else !CheckedVolume

        FreeTokenLine (
            &TokenList,
            &NumToken
        );
    } // while {Infinite}

    if (IsDisabled) {
        // Return NULL without restoring TokenLine pointers
        // Continues in Caller from current line
        return NULL;
    }

    // Restore original TokenLine pointers
    // Continues in Caller with original line
    File->Current08Ptr = FilePtr08;
    File->Current16Ptr = FilePtr16;

    return SubjectVolume;
} // static REFIT_VOLUME * GetStanzaVolume()

static
BOOLEAN AddSubmenu (
    LOADER_ENTRY *Entry,
    REFIT_FILE   *File,
    REFIT_VOLUME *Volume,
    CHAR16       *Title
) {
    REFIT_MENU_SCREEN   *SubScreen;
    LOADER_ENTRY        *SubEntry;
    UINTN                TokenCount;
    CHAR16              *GraphicsTag;
    CHAR16              *TmpName;
    CHAR16             **TokenList;
    REFIT_VOLUME        *TargetVolume;


    LOG_SEP(L"X");
    LOG_INCREMENT();
    BREAD_CRUMB(L"%a:  1 - START", __func__);

    // Get 'TargetVolume' and disabled status upfront
    TargetVolume = GetStanzaVolume (
        File, Volume
    );
    if (TargetVolume == NULL) {
        // NULL only returned if disabled
        #if REFIT_DEBUG > 0
        ALT_LOG(1, LOG_STAR_HEAD_SEP, L"SubMenu Entry is Disabled");
        #endif

        BREAD_CRUMB(L"%a:  1a 1 - END:- VOID", __func__);
        LOG_DECREMENT();
        LOG_SEP(L"X");

        return FALSE;
    }

    BREAD_CRUMB(L"%a:  2", __func__);
    SubScreen = InitializeSubScreen (Entry);
    if (SubScreen == NULL) {
        BREAD_CRUMB(L"%a:  2a 1 - END:- VOID", __func__);
        LOG_DECREMENT();
        LOG_SEP(L"X");

        return FALSE;
    }

    // Set defaults for the new entry
    // Will be modified based on lines read from the config file
    BREAD_CRUMB(L"%a:  3", __func__);
    SubEntry = CopyLoaderEntry (Entry);

    BREAD_CRUMB(L"%a:  4", __func__);
    if (SubEntry == NULL) {
        BREAD_CRUMB(L"%a:  4a 1", __func__);
        FreeMenuScreen (&SubScreen);

        BREAD_CRUMB(L"%a:  4a 2 - END:- VOID", __func__);
        LOG_DECREMENT();
        LOG_SEP(L"X");

        return FALSE;
    }

    BREAD_CRUMB(L"%a:  5", __func__);
    SubEntry->Enabled = TRUE;

    SetVolumeBadgeIcon (TargetVolume);
    SubEntry->Volume = TargetVolume;

    MY_FREE_IMAGE(SubEntry->me.BadgeImage);
    SubEntry->me.BadgeImage = egCopyImage (
        TargetVolume->VolBadgeImage
    );

    BREAD_CRUMB(L"%a:  6", __func__);
    GraphicsTag = NULL;
    while (1) {
        TokenCount = ReadTokenLine (
            File, &TokenList
        );
        if (TokenCount == 0 ||
            MyStriCmp (TokenList[0], L"}")
        ) {
            FreeTokenLine (
                &TokenList,
                &TokenCount
            );

            break;
        }

        LOG_SEP(L"X");
        BREAD_CRUMB(L"%a:  6a 1 - FOR LOOP:- START", __func__);
        if (MyStriCmp (TokenList[0], L"loader")) {
            BREAD_CRUMB(L"%a:  6a 1b", __func__);

            // Set the boot loader filename
            MY_FREE_POOL(SubEntry->LoaderPath);
            SubEntry->LoaderPath = StrDuplicate (
                TokenList[1]
            );
            SubEntry->Volume = Volume;
        }
        else if (MyStriCmp (TokenList[0], L"initrd")) {
            BREAD_CRUMB(L"%a:  6a 1d", __func__);
            MY_FREE_POOL(SubEntry->InitrdPath);
            SubEntry->InitrdPath = StrDuplicate (
                TokenList[1]
            );
        }
        else if (MyStriCmp (TokenList[0], L"options")) {
            BREAD_CRUMB(L"%a:  6a 1e", __func__);
            MY_FREE_POOL(SubEntry->LoadOptions);
            SubEntry->LoadOptions = StrDuplicate (
                TokenList[1]
            );
        }
        else if (MyStriCmp (TokenList[0], L"add_options")) {
            BREAD_CRUMB(L"%a:  6a 1f", __func__);

            MergeStrings (
                &SubEntry->LoadOptions,
                TokenList[1], L' '
            );
        }
        else if (
            GraphicsTag == NULL &&
            MyStriCmp (TokenList[0], L"graphics")
        ) {
            BREAD_CRUMB(L"%a:  6a 1g", __func__);
            // Delay actual processing
            GraphicsTag = StrDuplicate (
                (
                    TokenCount > 1
                ) ? TokenList[1] : L"on"
            );
        }
        else {
            BREAD_CRUMB(L"%a:  6a 1h - WARN ... ''%s' Token is Invalid!!", __func__, TokenList[0]);
        }

        BREAD_CRUMB(L"%a:  6a 2", __func__);
        FreeTokenLine (&TokenList, &TokenCount);

        BREAD_CRUMB(L"%a:  6a 3 - FOR LOOP:- END", __func__);
        LOG_SEP(L"X");
    } // while {Infinite}

    BREAD_CRUMB(L"%a:  7", __func__);
    MY_FREE_POOL(SubEntry->me.Title);
    TmpName = (Title != NULL)
        ? Title : L"Instance: Unknown";

    SubEntry->me.Title = PoolPrint (
        L"Load %s%s%s%s%s",
        TmpName,
        SetVolJoin (TmpName, TRUE                           ),
        SetVolKind (TmpName, Volume->VolName, Volume->FSType),
        SetVolFlag (TmpName, Volume->VolName                ),
        SetVolType (TmpName, Volume->VolName, Volume->FSType)
    );

    BREAD_CRUMB(L"%a:  8", __func__);
    if (SubEntry->InitrdPath != NULL) {
        BREAD_CRUMB(L"%a:  8a 1", __func__);
        MergeStrings (&SubEntry->LoadOptions, L"initrd=", L' ');
        MergeStrings (&SubEntry->LoadOptions, SubEntry->InitrdPath, 0);
        MY_FREE_POOL(SubEntry->InitrdPath);
        BREAD_CRUMB(L"%a:  8a 2", __func__);
    }

    BREAD_CRUMB(L"%a:  9", __func__);
    if (GraphicsTag != NULL) {
        BREAD_CRUMB(L"%a:  9a 1", __func__);
        if (!MyStriCmp (GraphicsTag, L"false") &&
            !MyStriCmp (GraphicsTag, L"off")   &&
            !MyStriCmp (GraphicsTag, L"0")
        ) {
            BREAD_CRUMB(L"%a:  9a 1a 1", __func__);
            SubEntry->UseGraphicsMode = TRUE;
        }
        MY_FREE_POOL(GraphicsTag);
    }

    BREAD_CRUMB(L"%a:  10", __func__);
    AddSubMenuEntry (
        SubScreen,
        (REFIT_MENU_ENTRY *) SubEntry
    );

    // DA-TAG: Investigate This
    //         Freeing the SubScreen below causes a hang
    //BREAD_CRUMB(L"%a:  10", __func__);
    //FreeMenuScreen (&Entry->me.SubScreen);

    BREAD_CRUMB(L"%a:  11", __func__);
    Entry->me.SubScreen = SubScreen;

    BREAD_CRUMB(L"%a:  12 - END:- VOID", __func__);
    LOG_DECREMENT();
    LOG_SEP(L"X");

    return TRUE;
} // static BOOLEAN AddSubmenu()

// Adds options from a configured stanza to a Loader Entry
// and returns that Entry. The caller is responsible
// for adding the Entry to the list of Entries.
// Previously called "AddStanzaEntries".
static
LOADER_ENTRY * InitializeStanza (
    REFIT_FILE   *File,
    REFIT_VOLUME *Volume,
    CHAR16       *Title
) {
    #if REFIT_DEBUG > 0
    static BOOLEAN  OtherCall = FALSE;
    #endif

    UINTN           TokenCount;
    CHAR8           FlagTypeOS;
    CHAR16         *GraphicsTag;
    CHAR16         *LoadOptions;
    CHAR16         *LoaderToken;
    CHAR16         *BootNumber;
    CHAR16        **TokenList;
    BOOLEAN         RetVal;
    BOOLEAN         HasPath;
    BOOLEAN         DoneIcon;
    BOOLEAN         DoneLoader;
    BOOLEAN         DefaultsSet;
    BOOLEAN         SeekSubmenu;
    BOOLEAN         AddedSubmenu;
    BOOLEAN         GotFirmwareTag;
    REFIT_VOLUME   *CurrentVolume;
    LOADER_ENTRY   *StanzaEntry;


    // Parse the config file to add options for a single stanza.
    // Stop when the token is "}" or the end of file is reached.
    #if REFIT_DEBUG > 0
    ALT_LOG(1, LOG_LINE_THIN_SEP,
        L"%s",
        (!OtherCall) ? L"FIRST STANZA" : L"NEXT STANZA"
    );
    OtherCall = TRUE;
    #endif

    // Get 'CurrentVolume' and disabled status upfront
    CurrentVolume = GetStanzaVolume (
        File, Volume
    );
    if (CurrentVolume == NULL) {
        // NULL only returned if disabled
        #if REFIT_DEBUG > 0
        ALT_LOG(1, LOG_STAR_HEAD_SEP, L"Stanza is Disabled");
        #endif

        return NULL;
    }

    // Prepare the menu entry
    StanzaEntry = InitializeLoaderEntry (NULL);
    if (StanzaEntry == NULL) {
        #if REFIT_DEBUG > 0
        ALT_LOG(1, LOG_STAR_SEPARATOR,
            L"Could *NOT* Initialise Stanza"
        );
        #endif

        return NULL;
    }

    MY_FREE_IMAGE(StanzaEntry->me.BadgeImage);
    StanzaEntry->me.BadgeImage = egCopyImage (
        CurrentVolume->VolBadgeImage
    );

    StanzaEntry->Title = (Title != NULL)
        ? PoolPrint (L"Manual Stanza: %s", Title)
        : StrDuplicate (L"Manual Stanza: Title *NOT* Found");
    StanzaEntry->me.Row        = 0;
    StanzaEntry->Enabled       = TRUE;
    StanzaEntry->Volume        = CurrentVolume;
    StanzaEntry->DiscoveryType = DISCOVERY_TYPE_MANUAL;

    LoaderToken    = LoadOptions              =  NULL;
    GraphicsTag    = BootNumber               =  NULL;
    AddedSubmenu   = DoneLoader               = FALSE;
    GotFirmwareTag = DefaultsSet = DoneIcon   = FALSE;

    while (1) {
        TokenCount = ReadTokenLine (
            File, &TokenList
        );
        if (TokenCount == 0 ||
            MyStriCmp (TokenList[0], L"}")
        ) {
            FreeTokenLine (
                &TokenList,
                &TokenCount
            );

            break;
        }

        // Set options to pass to the loader program - START
        if (GraphicsTag == NULL &&
            MyStriCmp (TokenList[0], L"graphics")
        ) {
            #if REFIT_DEBUG > 0
            ALT_LOG(1, LOG_THREE_STAR_MID, L"Handle Token:- 'graphics'");
            #endif

            // Delay actual processing
            GraphicsTag = StrDuplicate (
                (TokenCount > 1) ? TokenList[1] : L"on"
            );
        }
        else if (MyStriCmp (TokenList[0], L"ostype")) {
            #if REFIT_DEBUG > 0
            ALT_LOG(1, LOG_THREE_STAR_MID, L"Handle Token:- 'ostype'");
            #endif

            FlagTypeOS = TokenList[1][0];
            if (FlagTypeOS >= 'a' && FlagTypeOS <= 'z') {
                StanzaEntry->OSType = FlagTypeOS - 32;
            }
            else {
                StanzaEntry->OSType = FlagTypeOS;
            }
        }
        else if (MyStriCmp (TokenList[0], L"icon")) {
            #if REFIT_DEBUG > 0
            ALT_LOG(1, LOG_THREE_STAR_MID, L"Handle Token:- 'icon'");
            #endif

            if (AllowGraphicsMode) {
                MY_FREE_IMAGE(StanzaEntry->me.Image);
                StanzaEntry->me.Image = egLoadIcon (
                    SelfVolume->RootDir, TokenList[1],
                    GlobalConfig.IconSizes[ICON_SIZE_BIG]
                );

                if (StanzaEntry->me.Image == NULL) {
                    if (SelfVolume->DeviceHandle != Volume->DeviceHandle) {
                        // Check under 'Volume' if icon not found
                        // NB: Only if 'Volume' is not 'SelfVolume' (Currently always is)
                        StanzaEntry->me.Image = egLoadIcon (
                            CurrentVolume->RootDir, TokenList[1],
                            GlobalConfig.IconSizes[ICON_SIZE_BIG]
                        );
                    }

                    if (StanzaEntry->me.Image == NULL) {
                        if (CurrentVolume->DeviceHandle != Volume->DeviceHandle) {
                            // Check under 'CurrentVolume' if icon not found
                            // NB: Only if 'CurrentVolume' is not 'Volume'
                            StanzaEntry->me.Image = egLoadIcon (
                                CurrentVolume->RootDir, TokenList[1],
                                GlobalConfig.IconSizes[ICON_SIZE_BIG]
                            );
                        }

                        if (StanzaEntry->me.Image == NULL) {
                            // Set dummy image if icon not found
                            StanzaEntry->me.Image = DummyImage (
                                GlobalConfig.IconSizes[ICON_SIZE_BIG]
                            );
                        }
                    }
                }
            }

            DoneIcon = TRUE;
        }
        else if (MyStriCmp (TokenList[0], L"loader")) {
            #if REFIT_DEBUG > 0
            ALT_LOG(1, LOG_THREE_STAR_MID, L"Handle Token:- 'loader'");
            #endif

            HasPath = (
                TokenList[1] &&
                StrLen (TokenList[1]) > 0
            );
            if (HasPath) {
                if (!DoneIcon) {
                    MY_FREE_POOL(LoaderToken);
                    if (!GotFirmwareTag) {
                        LoaderToken = StrDuplicate (
                            TokenList[1]
                        );
                    }
                }
                else {
                    // Set the boot loader filename
                    MY_FREE_POOL(StanzaEntry->LoaderPath);
                    if (!GotFirmwareTag) {
                        StanzaEntry->LoaderPath = StrDuplicate (
                            TokenList[1]
                        );

                        #if REFIT_DEBUG > 0
                        ALT_LOG(1, LOG_LINE_NORMAL,
                            L"Add Loader Path:- '%s'",
                            StanzaEntry->LoaderPath
                        );
                        #endif

                        SetLoaderDefaults (
                            StanzaEntry, TokenList[1],
                            CurrentVolume
                        );
                    }

                    DefaultsSet = TRUE;
                    DoneLoader  = TRUE;
                } // if/else DoneIcon
            } // if HasPath
        }
        else if (MyStriCmp (TokenList[0], L"initrd")) {
            #if REFIT_DEBUG > 0
            ALT_LOG(1, LOG_THREE_STAR_MID, L"Handle Token:- 'initrd'");
            #endif

            MY_FREE_POOL(StanzaEntry->InitrdPath);
            if (!GotFirmwareTag) {
                StanzaEntry->InitrdPath = StrDuplicate (
                    TokenList[1]
                );
            }
        }
        else if (MyStriCmp (TokenList[0], L"options")) {
            #if REFIT_DEBUG > 0
            ALT_LOG(1, LOG_THREE_STAR_MID, L"Handle Token:- 'options'");
            #endif

            MY_FREE_POOL(LoadOptions);
            LoadOptions = StrDuplicate (
                TokenList[1]
            );
        }
        else if (MyStriCmp (TokenList[0], L"firmware_bootnum")) {
            #if REFIT_DEBUG > 0
            ALT_LOG(1, LOG_THREE_STAR_MID,
                L"Handle Token:- 'firmware_bootnum'"
            );
            #endif

            StanzaEntry->me.Tag = TAG_FIRMWARE_LOADER;

            StanzaEntry->me.BadgeImage = BuiltinIcon (
                BUILTIN_ICON_VOL_EFI
            );
            if (StanzaEntry->me.BadgeImage == NULL) {
                // Set dummy image if badge was not found
                StanzaEntry->me.BadgeImage = DummyImage (
                    GlobalConfig.IconSizes[ICON_SIZE_BADGE]
                );
            }

            DefaultsSet    = TRUE;
            GotFirmwareTag = TRUE;

            MY_FREE_POOL(BootNumber);
            BootNumber = StrDuplicate (
                TokenList[1]
            );
        }
        else {
            if (MyStriCmp (TokenList[0], L"submenuentry")) {
                #if REFIT_DEBUG > 0
                ALT_LOG(1, LOG_BLANK_LINE_SEP, L"X");
                ALT_LOG(1, LOG_LINE_SPECIAL, L"***[ Add SubMenu Entry ]***");
                #endif

                SeekSubmenu = AddSubmenu (
                    StanzaEntry, File,
                    CurrentVolume, TokenList[1]
                );
                if (!AddedSubmenu) {
                    AddedSubmenu = SeekSubmenu;
                }
            }
        } // Set options to pass to the loader program - End

        FreeTokenLine (
            &TokenList,
            &TokenCount
        );
    } // while {Infinite}

    if (!DoneLoader && LoaderToken && StrLen (LoaderToken) > 0) {
        #if REFIT_DEBUG > 0
        ALT_LOG(1, LOG_LINE_NORMAL, L"Add Loader Path:- '%s'", LoaderToken);
        #endif

        // Set the boot loader filename
        MY_FREE_POOL(StanzaEntry->LoaderPath);
        StanzaEntry->LoaderPath = StrDuplicate (
            LoaderToken
        );

        SetLoaderDefaults (
            StanzaEntry, LoaderToken,
            CurrentVolume
        );
        MY_FREE_POOL(LoaderToken);

        DefaultsSet = TRUE;
    }

    // Set Screen Title
    if (!GotFirmwareTag && CurrentVolume->VolName != NULL) {
        StanzaEntry->me.Title = PoolPrint (
            L"Load %s%s%s%s%s",
            StanzaEntry->Title,
            SetVolJoin (StanzaEntry->Title, TRUE                           ),
            SetVolKind (StanzaEntry->Title, Volume->VolName, Volume->FSType),
            SetVolFlag (StanzaEntry->Title, Volume->VolName                ),
            SetVolType (StanzaEntry->Title, Volume->VolName, Volume->FSType)
        );
    }
    else {
        if (!GotFirmwareTag) {
            StanzaEntry->me.Title = PoolPrint (
                L"Load %s",
                StanzaEntry->Title
            );
        }
        else {
            // Clear potentially wrongly set items
            MY_FREE_POOL(StanzaEntry->InitrdPath   );
            MY_FREE_POOL(StanzaEntry->LoaderPath   );
            MY_FREE_POOL(StanzaEntry->EfiLoaderPath);

            StanzaEntry->me.Title = PoolPrint (
                L"Load %s ... [Firmware Boot Number]",
                StanzaEntry->Title
            );

            StanzaEntry->EfiBootNum = StrToHex (
                BootNumber,
                0, 16
            );
        }
    }

    // Set load options, if any
    // DA-TAG: Remove any previously set values first
    MY_FREE_POOL(StanzaEntry->LoadOptions);
    if (LoadOptions != NULL && StrLen (LoadOptions) > 0) {
        StanzaEntry->LoadOptions = StrDuplicate (
            LoadOptions
        );
    }

    if (AddedSubmenu) {
        RetVal = GetMenuEntryReturn (
            &StanzaEntry->me.SubScreen
        );
        if (!RetVal) {
            FreeMenuScreen (&StanzaEntry->me.SubScreen);
        }
    }

    if (StanzaEntry->InitrdPath != NULL  &&
        StrLen (StanzaEntry->InitrdPath) > 0
    ) {
        if (StanzaEntry->LoadOptions != NULL  &&
            StrLen (StanzaEntry->LoadOptions) > 0
        ) {
            MergeStrings (
                &StanzaEntry->LoadOptions,
                L"initrd=", L' '
            );
            MergeStrings (
                &StanzaEntry->LoadOptions,
                StanzaEntry->InitrdPath, 0
            );
        }
        else {
            if (StanzaEntry->LoadOptions != NULL  &&
                StrLen (StanzaEntry->LoadOptions) == 0
            ) {
                MY_FREE_POOL(StanzaEntry->LoadOptions);
            }

            StanzaEntry->LoadOptions = PoolPrint (
                L"initrd=%s",
                StanzaEntry->InitrdPath
            );
        }

        MY_FREE_POOL(StanzaEntry->InitrdPath);
    }

    if (!DefaultsSet) {
        // No "loader" line ... Set a bogus one
        SetLoaderDefaults (
            StanzaEntry,
            L"\\EFI\\BOOT\\bogusnemo.efi",
            CurrentVolume
        );
    }

    if (AllowGraphicsMode && StanzaEntry->me.Image == NULL) {
        // Still no icon ... set dummy image
        StanzaEntry->me.Image = DummyImage (
            GlobalConfig.IconSizes[ICON_SIZE_BIG]
        );
    }

    if (GraphicsTag != NULL) {
        if (!MyStriCmp (GraphicsTag, L"false") &&
            !MyStriCmp (GraphicsTag, L"off")   &&
            !MyStriCmp (GraphicsTag, L"0")
        ) {
            StanzaEntry->UseGraphicsMode = TRUE;
        }
        MY_FREE_POOL(GraphicsTag);
    }

    MY_FREE_POOL(LoadOptions);
    MY_FREE_POOL(BootNumber);

    return StanzaEntry;
} // static LOADER_ENTRY * InitializeStanza()

// Create an options file based on /etc/fstab. The resulting file has two options
// lines, one of which boots the system with "ro root={rootfs}" and the other of
// which boots the system with "ro root={rootfs} single", where "{rootfs}" is
// the filesystem identifier associated with the "/" line in /etc/fstab.
static
REFIT_FILE * GenerateOptionsFromEtcFstab (
    REFIT_VOLUME *Volume
) {
    EFI_STATUS    Status;
    UINTN         i;
    UINTN         TokenCount;
    CHAR16      **TokenList;
    CHAR16       *Line;
    CHAR16       *Root;
    REFIT_FILE   *Fstab;
    REFIT_FILE   *Options;


    LOG_SEP(L"X");
    LOG_INCREMENT();
    BREAD_CRUMB(L"%a:  1 - START", __func__);

    if (!FileExists (Volume->RootDir, L"\\etc\\fstab")) {
        BREAD_CRUMB(L"%a:  1a 1 - END:- return NULL - '\\etc\\fstab' *DOES NOT* Exist", __func__);
        LOG_DECREMENT();
        LOG_SEP(L"X");

        // Early Return
        return NULL;
    }

    BREAD_CRUMB(L"%a:  2", __func__);
    Options = AllocateZeroPool (sizeof (REFIT_FILE));
    if (Options == NULL) {
        BREAD_CRUMB(L"%a:  2a 1 - END:- return NULL - OUT OF MEMORY!!", __func__);
        LOG_DECREMENT();
        LOG_SEP(L"X");

        // Early Return
        return NULL;
    }

    BREAD_CRUMB(L"%a:  3", __func__);
    Fstab = AllocateZeroPool (sizeof (REFIT_FILE));
    if (Fstab == NULL) {
        BREAD_CRUMB(L"%a:  3a 1 - END:- return NULL - OUT OF MEMORY!!", __func__);
        LOG_DECREMENT();
        LOG_SEP(L"X");

        MY_FREE_FILE(Options);

        // Early Return
        return NULL;
    }

    BREAD_CRUMB(L"%a:  4", __func__);
    Status = RefitReadFile (Volume->RootDir, L"\\etc\\fstab", Fstab, &i);

    BREAD_CRUMB(L"%a:  5", __func__);
    if (EFI_ERROR(Status)) {
        CheckError (Status, L"while reading /etc/fstab");
        BREAD_CRUMB(L"%a:  5a 1 - END:- return NULL - '\\etc\\fstab' is Unreadable", __func__);
        LOG_DECREMENT();
        LOG_SEP(L"X");

        MY_FREE_FILE(Options);
        MY_FREE_FILE(Fstab);

        // Early Return
        return NULL;
    }

    BREAD_CRUMB(L"%a:  6", __func__);
    // File read; locate root fs and create entries
    Options->Encoding = ENCODING_UTF16_LE;

    BREAD_CRUMB(L"%a:  7", __func__);
    while (1) {
        TokenCount = ReadTokenLine (
            Fstab, &TokenList
        );
        if (TokenCount == 0) {
            FreeTokenLine (
                &TokenList,
                &TokenCount
            );

            break;
        }

        #if REFIT_DEBUG > 0
        ALT_LOG(1, LOG_THREE_STAR_MID,
            L"Read Line Holding %d Token%s from '/etc/fstab'",
            TokenCount,
            (TokenCount == 1) ? L"" : L"s"
        );
        #endif

        LOG_SEP(L"X");
        BREAD_CRUMB(L"%a:  7a 1 - WHILE LOOP:- START", __func__);
        if (TokenCount > 2) {
            BREAD_CRUMB(L"%a:  7a 1a 1", __func__);
            if (StrCmp (TokenList[1], L"\\") == 0) {
                BREAD_CRUMB(L"%a:  7a 1a 1a 1", __func__);
                Root = PoolPrint (
                    L"%s",
                    TokenList[0]
                );
            }
            else if (StrCmp (TokenList[2], L"\\") == 0) {
                BREAD_CRUMB(L"%a:  7a 1a 1b 1", __func__);
                Root = PoolPrint (
                    L"%s=%s",
                    TokenList[0],
                    TokenList[1]
                );
            }
            else {
                BREAD_CRUMB(L"%a:  7a 1a 1c 1", __func__);
                Root = NULL;
            }

            BREAD_CRUMB(L"%a:  7a 1a 2", __func__);
            if (Root != NULL &&
                Root[0] != L'\0'
            ) {
                BREAD_CRUMB(L"%a:  7a 1a 2a 1", __func__);
                for (i = 0; i < StrLen (Root); i++) {
                    LOG_SEP(L"X");
                    BREAD_CRUMB(L"%a:  7a 1a 2a 1a 1 - FOR LOOP:- START", __func__);
                    if (Root[i] == '\\') {
                        BREAD_CRUMB(L"%a:  7a 1a 2a 1a 1a 1 - Flip Slash", __func__);
                        Root[i] = '/';
                    }
                    BREAD_CRUMB(L"%a:  7a 1a 2a 1a 2 - FOR LOOP:- END", __func__);
                    LOG_SEP(L"X");
                }

                BREAD_CRUMB(L"%a:  7a 1a 2a 2", __func__);
                Line = PoolPrint (
                    L"\"Boot with Default Options\"    \"ro root=%s\"\n",
                    Root
                );

                BREAD_CRUMB(L"%a:  7a 1a 2a 3", __func__);
                MergeStrings (
                    (CHAR16 **) &(Options->BufferData),
                    Line, 0
                );

                BREAD_CRUMB(L"%a:  7a 1a 2a 4", __func__);
                MY_FREE_POOL(Line);

                BREAD_CRUMB(L"%a:  7a 1a 2a 5", __func__);
                Line = PoolPrint (
                    L"\"Boot into SingleUser Mode\"    \"ro root=%s single\"\n",
                    Root
                );

                BREAD_CRUMB(L"%a:  7a 1a 2a 6", __func__);
                MergeStrings (
                    (CHAR16**) &(Options->BufferData), Line, 0
                );

                BREAD_CRUMB(L"%a:  7a 1a 2a 7", __func__);
                MY_FREE_POOL(Line);

                BREAD_CRUMB(L"%a:  7a 1a 2a 8", __func__);
                Options->BufferSize = StrSize (
                    (CHAR16 *) Options->BufferData
                );
            } // if

            BREAD_CRUMB(L"%a:  7a 1a 3", __func__);
            MY_FREE_POOL(Root);
        } // if

        BREAD_CRUMB(L"%a:  7a 2", __func__);
        FreeTokenLine (&TokenList, &TokenCount);

        BREAD_CRUMB(L"%a:  7a 3 - FOR LOOP:- END", __func__);
        LOG_SEP(L"X");
    } // while {Infinite}

    BREAD_CRUMB(L"%a:  8", __func__);
    if (Options->BufferData == NULL) {
        BREAD_CRUMB(L"%a:  8a 1", __func__);
        MY_FREE_POOL(Options);
    }
    else {
        BREAD_CRUMB(L"%a:  8b 1", __func__);
        Options->Current08Ptr = (CHAR8  *) Options->BufferData;
        Options->Current16Ptr = (CHAR16 *) Options->BufferData;
        Options->End08Ptr     = Options->Current08Ptr + Options->BufferSize;
        Options->End16Ptr     = Options->Current16Ptr + (Options->BufferSize >> 1);
    }

    BREAD_CRUMB(L"%a:  9", __func__);
    MY_FREE_FILE(Fstab);

    BREAD_CRUMB(L"%a:  10 - END:- return REFIT_FILE *Options", __func__);
    LOG_DECREMENT();
    LOG_SEP(L"X");

    return Options;
} // static REFIT_FILE * GenerateOptionsFromEtcFstab()

// Create options from partition type codes. Specifically, if the earlier
// partition scan found a partition with a type code corresponding to a root
// filesystem according to the Freedesktop.org Discoverable Partitions Spec
// (http://www.freedesktop.org/wiki/Specifications/DiscoverablePartitionsSpec/),
// this function returns an appropriate file with two lines, one with
// "ro root=/dev/disk/by-partuuid/{GUID}" and the other with that plus "single".
// Note that this function returns the LAST partition found with the
// appropriate type code, so this will work poorly on dual-boot systems or
// if the type code is set incorrectly.
static
REFIT_FILE * GenerateOptionsFromPartTypes (VOID) {
    CHAR16       *WriteStatus;
    CHAR16       *GuidString;
    CHAR16       *Line;
    REFIT_FILE   *Options;


    LOG_SEP(L"X");
    LOG_INCREMENT();
    BREAD_CRUMB(L"%a:  1 - START", __func__);
    if (GlobalConfig.DiscoveredRoot == NULL) {
        BREAD_CRUMB(L"%a:  1a 1 - END:- !GlobalConfig.DiscoveredRoot return NULL", __func__);
        LOG_DECREMENT();
        LOG_SEP(L"X");

        return NULL;
    }

    BREAD_CRUMB(L"%a:  2", __func__);
    WriteStatus = (
        GlobalConfig.DiscoveredRoot->IsMarkedReadOnly
    ) ? L"ro" : L"rw";

    BREAD_CRUMB(L"%a:  3", __func__);
    Options = AllocateZeroPool (
        sizeof (REFIT_FILE)
    );
    if (Options == NULL) {
        BREAD_CRUMB(L"%a:  2a 1 - END:- !Options return NULL", __func__);
        LOG_DECREMENT();
        LOG_SEP(L"X");

        return NULL;
    }

    BREAD_CRUMB(L"%a:  4", __func__);
    GuidString = GuidAsString (
        &(GlobalConfig.DiscoveredRoot->PartGuid)
    );
    if (GuidString != NULL) {
        BREAD_CRUMB(L"%a:  4a 1", __func__);
        ToLower (GuidString);

        BREAD_CRUMB(L"%a:  4a 2", __func__);
        Line = PoolPrint (
            L"\"Boot with Default Options\"    \"%s root=/dev/disk/by-partuuid/%s\"\n",
            WriteStatus, GuidString
        );
        MergeStrings (
            (CHAR16 **) &(Options->BufferData), Line, 0
        );
        MY_FREE_POOL(Line);

        BREAD_CRUMB(L"%a:  4a 3", __func__);
        Line = PoolPrint (
            L"\"Boot into SingleUser Mode\"    \"%s root=/dev/disk/by-partuuid/%s single\"\n",
            WriteStatus, GuidString
        );

        BREAD_CRUMB(L"%a:  4a 4", __func__);
        MergeStrings (
            (CHAR16 **) &(Options->BufferData), Line, 0
        );

        BREAD_CRUMB(L"%a:  4a 5", __func__);
        MY_FREE_POOL(Line);
        MY_FREE_POOL(GuidString);
    } // if (GuidString)

    BREAD_CRUMB(L"%a:  5", __func__);
    Options->Encoding     = ENCODING_UTF16_LE;
    Options->Current08Ptr = (CHAR8  *) Options->BufferData;
    Options->Current16Ptr = (CHAR16 *) Options->BufferData;
    Options->BufferSize   = StrSize ((CHAR16 *) Options->BufferData);
    Options->End08Ptr     = Options->Current08Ptr +  Options->BufferSize;
    Options->End16Ptr     = Options->Current16Ptr + (Options->BufferSize >> 1);

    BREAD_CRUMB(L"%a:  6 - END:- return REFIT_FILE *Options", __func__);
    LOG_DECREMENT();
    LOG_SEP(L"X");

    return Options;
} // static REFIT_FILE * GenerateOptionsFromPartTypes()

static
#if REFIT_DEBUG < 1
VOID ExitOuter (VOID) {
#else
VOID ExitOuter (
    BOOLEAN    ValidInclude,
    BOOLEAN    NotRunBefore
) {
    EFI_STATUS Status;
#endif


    // Set a few defaults if required
    if (GlobalConfig.DontScanVolumes == NULL) {
        GlobalConfig.DontScanVolumes = StrDuplicate (
            DONT_SCAN_VOLUMES
        );
    }
    if (GlobalConfig.WindowsRecoveryFiles == NULL) {
        GlobalConfig.WindowsRecoveryFiles = StrDuplicate (
            WINDOWS_RECOVERY_FILES
        );
    }
    if (GlobalConfig.MacOSRecoveryFiles == NULL) {
        GlobalConfig.MacOSRecoveryFiles = StrDuplicate (
            MACOS_RECOVERY_FILES
        );
    }
    if (GlobalConfig.DefaultSelection == NULL) {
        GlobalConfig.DefaultSelection = StrDuplicate (
            L"+"
        );
    }

    SyncShowTools();
    SyncToolPaths();
    SyncAlsoScan();
    SyncDontScanDirs();
    SyncDontScanFiles();
    SyncLinuxPrefixes();

    // Forced Default Settings
    if (AppleFirmware) {
        GlobalConfig.RansomDrives = FALSE;

        // Disable RescanDXE on Mac
        // Unless Forced on by User
        GlobalConfig.RescanDXE = BaseRescanDXE;
    }
    else {
        GlobalConfig.SetAppleFB     = FALSE;
        GlobalConfig.NvramProtect   = FALSE;
        GlobalConfig.NvramProtectEx = FALSE;
    }

    if (GlobalConfig.EnableTouch) {
        // Disable Mouse if Touch Active
        GlobalConfig.EnableMouse = FALSE;
    }

    if (GlobalConfig.SyncTrust  != ENFORCE_TRUST_NONE) {
        GlobalConfig.DirectBoot  = FALSE;
        GlobalConfig.Timeout     =     0;
    }

    if (GlobalConfig.BadRamTagType < -1 ||
        GlobalConfig.BadRamTagType >  8
    ) {
        // Disable on Invalid Config
        GlobalConfig.BadRamTagType = 0;
    }

    #if REFIT_DEBUG > 0
    if (NotRunBefore) MuteLogger = FALSE;
    #endif

    if (!GlobalConfig.TextOnly                   &&
        !FileExists (SelfDir, L"icons")          &&
        !FileExists (SelfDir, GlobalConfig.IconsDir)
    ) {
        #if REFIT_DEBUG > 0
        LOG_MSG(
            "%s  - WARN: Could *NOT* Find Icons Folder ... Use Text-Only Mode",
            OffsetNext
        );
        #endif

        GlobalConfig.TextOnly = ForceTextOnly = TRUE;
    }

    #if REFIT_DEBUG > 0
    if (!FoundFontImage) {
        FoundFontImage = TRUE;

        LOG_MSG(
            "%s  - WARN: Defined Font File *IS NOT* Valid ... Use Default Font",
            OffsetNext
        );
    }

    LOG_MSG("\n");
    Status = (ValidInclude) ? EFI_SUCCESS : EFI_WARN_STALE_DATA;
    LOG_MSG("Process Configuration Options ... %r", Status);
    LOG_MSG("\n\n");
    #endif

    BaseRescanDXE = FALSE;
} // static VOID ExitOuter()

static
VOID BadFlag (
    CHAR16   *Flag,
    CHAR16   *TokenName,
    BOOLEAN   NotRunBefore
) {
    CHAR16   *MsgStr;


    MsgStr = PoolPrint (
        L"WARN: Invalid '%s' Token:- '%s'",
        TokenName, Flag
    );

    #if REFIT_DEBUG > 0
    if (NotRunBefore) MuteLogger = FALSE;
    LOG_MSG("%s  - %s", OffsetNext, MsgStr);
    if (NotRunBefore) MuteLogger = TRUE;
    #endif

    SwitchToText (FALSE);
    PrintUglyText (MsgStr, NEXTLINE);
    PauseForKey();
    MY_FREE_POOL(MsgStr);
} // static VOID BadFlag()

// Get a Single Line of Text From a File
CHAR16 * ReadLine (
    IN  REFIT_FILE         *File
) {
    CHAR16                 *Line;
    CHAR16                 *qChar16;
    CHAR16                 *pChar16;
    CHAR16                 *LineEndChar16;
    CHAR16                 *LineStartChar16;
    CHAR8                  *pChar08;
    CHAR8                  *LineEndChar08;
    CHAR8                  *LineStartChar08;
    UINTN                   LineLength;


    if (File->BufferData == NULL) {
        // Early Return
        return NULL;
    }

    if (File->Encoding != ENCODING_UTF8      &&
        File->Encoding != ENCODING_UTF16_LE  &&
        File->Encoding != ENCODING_ISO8859_1
    ) {
        // Early Return ... Unsupported Encoding
        return NULL;
    }

    if (File->Encoding == ENCODING_UTF8 ||
        File->Encoding == ENCODING_ISO8859_1
    ) {
        pChar08 = File->Current08Ptr;
        if (pChar08 >= File->End08Ptr) {
            // Early Return
            return NULL;
        }

        LineStartChar08 = pChar08;
        for (; pChar08 < File->End08Ptr; pChar08++) {
            if (*pChar08 == 13 || *pChar08 == 10) {
                break;
            }
        }
        LineEndChar08 = pChar08;
        for (; pChar08 < File->End08Ptr; pChar08++) {
            if (*pChar08 != 13 && *pChar08 != 10) {
                break;
            }
        }
        File->Current08Ptr = pChar08;

        LineLength = (UINTN) (LineEndChar08 - LineStartChar08) + 1;
        Line = AllocatePool (
            sizeof (CHAR16) * LineLength
        );
        if (Line == NULL) {
            // Early Return
            return NULL;
        }

        qChar16 = Line;
        if (File->Encoding == ENCODING_ISO8859_1) {
            for (
                pChar08 = LineStartChar08;
                pChar08 < LineEndChar08;
            ) {
                *qChar16++ = *pChar08++;
            }
        }
        else {
            if (File->Encoding == ENCODING_UTF8) {
                // DA-TAG: Investigate This
                //         Actually handle UTF-8
                //         Currently just duplicates previous block
                for (
                    pChar08 = LineStartChar08;
                    pChar08 < LineEndChar08;
                ) {
                    *qChar16++ = *pChar08++;
                }
            }
        }
        *qChar16 = 0;

        return Line;
    }

    // Encoding is ENCODING_UTF16_LE
    pChar16 = File->Current16Ptr;
    if (pChar16 >= File->End16Ptr) {
        // Early Return
        return NULL;
    }

    LineStartChar16 = pChar16;
    for (; pChar16 < File->End16Ptr; pChar16++) {
        if (*pChar16 == 13 || *pChar16 == 10) {
            break;
        }
    }
    LineEndChar16 = pChar16;
    for (; pChar16 < File->End16Ptr; pChar16++) {
        if (*pChar16 != 13 && *pChar16 != 10) {
            break;
        }
    }
    File->Current16Ptr = pChar16;

    LineLength = (UINTN) (LineEndChar16 - LineStartChar16) + 1;
    Line = AllocatePool (
        sizeof (CHAR16) * LineLength
    );
    if (Line == NULL) {
        // Early Return
        return NULL;
    }

    for (
        pChar16 = LineStartChar16,
        qChar16 = Line; pChar16 < LineEndChar16;
    ) {
        *qChar16++ = *pChar16++;
    }
    *qChar16 = 0;

    return Line;
} // CHAR16 * ReadLine

EFI_STATUS RefitReadFile (
    IN     EFI_FILE_HANDLE  BaseDir,
    IN     CHAR16          *FileName,
    IN OUT REFIT_FILE      *File,
    OUT    UINTN           *size
) {
    EFI_STATUS              Status;
    EFI_FILE_HANDLE         FileHandle;
    EFI_FILE_INFO          *FileInfo;
    CHAR16                 *Message;
    UINT64                  ReadSize;


    File->BufferData = NULL;
    File->BufferSize =    0;
    *size            =    0;

    // Read File and Allocate Buffer
    Status = REFIT_CALL_5_WRAPPER(
        BaseDir->Open, BaseDir,
        &FileHandle, FileName,
        RefitReadOnly, 0
    );
    if (EFI_ERROR(Status)) {
        Message = PoolPrint (
            L"While Loading File:- '%s'",
            FileName
        );
        CheckError (
            Status, Message
        );
        MY_FREE_POOL(Message);

        // Early Return
        return Status;
    }

    FileInfo = LibFileInfo (FileHandle);
    if (FileInfo == NULL) {
        // DA-TAG: Invesigate This
        //         Print and Register Error
        REFIT_CALL_1_WRAPPER(
            FileHandle->Close, FileHandle
        );

        // Early Return
        return EFI_LOAD_ERROR;
    }
    ReadSize = FileInfo->FileSize;
    MY_FREE_POOL(FileInfo);

    File->BufferSize = (UINTN) ReadSize;

    File->BufferData = AllocatePool (
        File->BufferSize
    );
    if (File->BufferData == NULL) {
       // DA-TAG: Invesigate This
       //         Print and Register Error
       REFIT_CALL_1_WRAPPER(
           FileHandle->Close, FileHandle
       );

       // Early Return
       return EFI_OUT_OF_RESOURCES;
    }

    Status = REFIT_CALL_3_WRAPPER(
        FileHandle->Read, FileHandle,
        &File->BufferSize, File->BufferData
    );
    if (EFI_ERROR(Status)) {
        Message = PoolPrint (
            L"While Loading File:- '%s'",
            FileName
        );
        CheckError (Status, Message);
        MY_FREE_POOL(Message);

        // DA-TAG: Invesigate This
        //         Print and Register Error
        REFIT_CALL_1_WRAPPER(
            FileHandle->Close, FileHandle
        );

        MY_FREE_POOL(File->BufferData);

        // Early Return
        return Status;
    }

    *size = File->BufferSize;

    REFIT_CALL_1_WRAPPER(
        FileHandle->Close, FileHandle
    );

    // Setup for Reading
    File->Current08Ptr = (CHAR8  *) File->BufferData;
    File->Current16Ptr = (CHAR16 *) File->BufferData;
    File->End08Ptr     = File->Current08Ptr +  File->BufferSize;
    File->End16Ptr     = File->Current16Ptr + (File->BufferSize >> 1);

    // DA_TAG: Investigate This
    //         Detect Other Encodings
    //         Some are also Implemented
    //
    // Detect Encoding ... Default: Translate CHAR8 to CHAR16 1:1
    File->Encoding = ENCODING_ISO8859_1;
    if (File->BufferSize >= 4) {
        if (File->BufferData[0] == 0xFF &&
            File->BufferData[1] == 0xFE
        ) {
            // BOM in UTF-16 little endian (or UTF-32 little endian)
            File->Encoding = ENCODING_UTF16_LE; // Use CHAR16 as is
            File->Current16Ptr++;
        }
        else if (
            File->BufferData[0] == 0xEF &&
            File->BufferData[1] == 0xBB &&
            File->BufferData[2] == 0xBF
        ) {
            // BOM in UTF-8
            File->Encoding = ENCODING_UTF8; // Translate from UTF-8 to UTF-16
            File->Current08Ptr += 3;
        }
        else {
            if (File->BufferData[1] == 0 &&
                File->BufferData[3] == 0
            ) {
                File->Encoding = ENCODING_UTF16_LE; // Use CHAR16 as is
            }
        }
    }

    return EFI_SUCCESS;
} // EFI_STATUS RefitReadFile()

//
// Get a line of tokens from a file
//
UINTN ReadTokenLine (
    IN  REFIT_FILE         *File,
    OUT CHAR16           ***TokenList
) {
    BOOLEAN                 LineFinished;
    BOOLEAN                 IsQuoted;
    CHAR16                 *Token;
    CHAR16                 *Line;
    CHAR16                 *p;
    UINTN                   TokenCount;


    *TokenList = NULL;

    IsQuoted = FALSE;
    TokenCount = 0;
    while (TokenCount == 0) {
        Line = ReadLine (File);
        if (Line == NULL) {
            return 0;
        }

        p = Line;
        LineFinished = FALSE;
        while (!LineFinished) {
            // Skip whitespace and find start of token
            while (!IsQuoted &&
                (
                    *p == ' '  ||
                    *p == '\t' ||
                    *p == '='  ||
                    *p == ','
                )
            ) {
                p++;
            } // while

            if (*p == 0 || *p == '#') {
                break;
            }

            if (*p == '"') {
               IsQuoted = !IsQuoted;
               p++;
            }

            Token = p;

            // Find end of token
            while (KeepReading (p, &IsQuoted)) {
               if ((*p == L'/') && !IsQuoted) {
                   // Switch 'Unix style' to 'DOS style' directory separators
                   *p = L'\\';
               }
               p++;
            } // while

            if (*p == L'\0' || *p == L'#') {
                LineFinished = TRUE;
            }
            *p++ = 0;

            AddListElement (
                (VOID ***) TokenList,
                &TokenCount,
                (VOID *) StrDuplicate (Token)
            );
        } // while !LineFinished

        MY_FREE_POOL(Line);
    } // while TokenCount == 0

    return TokenCount;
} // UINTN ReadTokenLine()

VOID FreeTokenLine (
    IN OUT CHAR16        ***TokenList,
    IN OUT UINTN           *TokenCount
) {
    // DA-TAG: Investigate this
    //         Also free the items
    FreeList (
        (VOID ***) TokenList,
        TokenCount
    );
} // VOID FreeTokenLine()

// Read the user-configured menu entries from config.conf
// and add/delete entries based on file contents.
VOID ScanUserConfigured (
    CHAR16 *FileName
) {
    #if REFIT_DEBUG > 0
    CHAR16                 *TmpName;
    CHAR16                 *CountStr;
    UINTN                   LogLineType;
    #endif

    EFI_STATUS             Status;
    REFIT_FILE            *File;
    CHAR16               **TokenList;
    UINTN                  size;
    UINTN                  TokenCount;
    LOADER_ENTRY          *Entry;


    if (!ManualInclude) {
        LOG_SEP(L"X");
        LOG_INCREMENT();
        BREAD_CRUMB(L"%a:  A - START", __func__);

        TotalEntryCount = ValidEntryCount = 0;
    }

    File = AllocateZeroPool (sizeof (REFIT_FILE));
    if (File == NULL) {
        BREAD_CRUMB(L"%a:  X - END:- VOID Out of Memory", __func__);
        LOG_DECREMENT();
        LOG_SEP(L"X");

        return;
    }

    if (FileExists (SelfDir, FileName)) {
        Status = RefitReadFile (SelfDir, FileName, File, &size);
        if (!EFI_ERROR(Status)) {
            while (1) {
                TokenCount = ReadTokenLine (
                    File, &TokenList
                );
                if (TokenCount == 0) {
                    FreeTokenLine (
                        &TokenList,
                        &TokenCount
                    );

                    break;
                }

                if (TokenCount > 1 &&
                    MyStriCmp (TokenList[0], L"menuentry")
                ) {
                    TotalEntryCount = TotalEntryCount + 1;

                    Entry = InitializeStanza (
                        File, SelfVolume, TokenList[1]
                    );
                    if (Entry == NULL) {
                        FreeTokenLine (
                            &TokenList,
                            &TokenCount
                        );
                        continue;
                    }

                    ValidEntryCount = ValidEntryCount + 1;
                    #if REFIT_DEBUG > 0
                    TmpName = (SelfVolume->VolName != NULL)
                        ? SelfVolume->VolName : Entry->LoaderPath;
                    LOG_MSG(
                        "%s  - Found %s%s%s%s%s",
                        OffsetNext,
                        Entry->Title,
                        SetVolJoin (Entry->Title, FALSE     ),
                        SetVolKind (Entry->Title, TmpName, 0),
                        SetVolFlag (Entry->Title, TmpName   ),
                        SetVolType (Entry->Title, TmpName, 0)
                    );
                    #endif

                    if (Entry->me.SubScreen == NULL) {
                        GenerateSubScreen (
                            Entry,
                            SelfVolume, TRUE
                        );
                    }

                    AddMenuEntry (
                        MainMenu,
                        (REFIT_MENU_ENTRY *) Entry
                    );
                }
                else {
                    if (!ManualInclude                        &&
                        TokenCount == 2                       &&
                        !MyStriCmp (TokenList[1], FileName)   &&
                        MyStriCmp  (TokenList[0], L"include") &&
                        MyStriCmp  (FileName, GlobalConfig.ConfigFilename)

                    ) {
                        // Scan manual stanza include file
                        #if REFIT_DEBUG > 0
                        #   if REFIT_DEBUG < 2
                        ALT_LOG(1, LOG_BLANK_LINE_SEP, L"X");
                        ALT_LOG(1, LOG_THREE_STAR_MID,
                            L"Process Include File for Manual Stanzas"
                        );
                        #   else
                        LOG_SEP(L"X");
                        BREAD_CRUMB(L"%a:  A1 - INCLUDE FILE (%s): START", __func__,
                            TokenList[1]
                        );
                        #   endif
                        #endif

                        ManualInclude =  TRUE;
                        ScanUserConfigured (
                            TokenList[1]
                        );
                        ManualInclude = FALSE;

                        #if REFIT_DEBUG > 0
                        #   if REFIT_DEBUG < 2
                        ALT_LOG(1, LOG_THREE_STAR_MID,
                            L"Scanned Include File for Manual Stanzas"
                        );
                        #   else
                        BREAD_CRUMB(L"%a:  A2 - INCLUDE FILE (%s): END", __func__,
                            TokenList[1]
                        );
                        LOG_SEP(L"X");
                        #   endif
                        #endif
                    }
                }

                FreeTokenLine (&TokenList, &TokenCount);
            } // while {Infinite}
        } // if !EFI_ERROR(Status)
    } // if FileExists

    MY_FREE_FILE(File);

    #if REFIT_DEBUG > 0
    CountStr = (
        ValidEntryCount > 0
    ) ? PoolPrint (
        L"%d", ValidEntryCount
    ) : NULL;

    if (ManualInclude) {
        LogLineType = LOG_THREE_STAR_MID;
    }
    else {
        LogLineType = LOG_STAR_HEAD_SEP;
        ALT_LOG(1, LOG_BLANK_LINE_SEP, L"X");
    }

    ALT_LOG(1, LogLineType,
        L"Processed %d Manual Stanza%s in '%s'%s%s%s%s",
        TotalEntryCount,
        (TotalEntryCount == 1) ? L""      : L"s",
        FileName,
        (TotalEntryCount == 0) ? L""      : L" ... Found ",
        (ValidEntryCount  > 0) ? CountStr : (TotalEntryCount == 0) ? L"" : L"0",
        (TotalEntryCount == 0) ? L""      : L" Valid/Active Stanza",
        (ValidEntryCount == 1) ? L""      : (TotalEntryCount == 0) ? L"" : L"s"
    );
    MY_FREE_POOL(CountStr);
    #endif

    if (ManualInclude) {
        ManualInclude = FALSE;
    }
    else {
        BREAD_CRUMB(L"%a:  Z - END:- VOID", __func__);
        LOG_DECREMENT();
        LOG_SEP(L"X");
    }
} // VOID ScanUserConfigured()

// Read a Linux kernel options file for a Linux boot loader into memory.
// The LoaderPath and Volume variables identify the location of the options file,
// but not its name -- you pass this function the filename of the Linux kernel,
// initial RAM disk, or other file in the target directory, and this function
// finds the file with a name in the comma-delimited list of names specified by
// LINUX_OPTIONS_FILENAMES within that directory and loads it. If a RefindPlus
// options file cannot be found, try to generate minimal options from the
// /etc/fstab file on the same volume as the kernel. This typically only
// works if the kernel is being read from the Linux root filesystem.
//
// The return value is a pointer to the REFIT_FILE handle for the file,
// or NULL if it was not found.
REFIT_FILE * ReadLinuxOptionsFile (
    IN CHAR16              *LoaderPath,
    IN REFIT_VOLUME        *Volume
) {
    EFI_STATUS              Status;
    CHAR16                 *OptionsFilename;
    CHAR16                 *FullFilename;
    CHAR16                 *BaseFilename;
    UINTN                   size, i;
    BOOLEAN                 FileFound;
    REFIT_FILE             *File;


    LOG_SEP(L"X");
    LOG_INCREMENT();
    BREAD_CRUMB(L"%a:  1 - START", __func__);

    BREAD_CRUMB(L"%a:  2", __func__);
    File         =  NULL;
    FileFound    = FALSE;
    BaseFilename =  NULL;
    FullFilename = FindPath (LoaderPath);

    i = 0;
    while (!FileFound && FullFilename != NULL) {
        OptionsFilename = FindCommaDelimited (
            LINUX_OPTIONS_FILENAMES, i++
        );
        if (OptionsFilename == NULL) break;

        LOG_SEP(L"X");
        BaseFilename = StrDuplicate (
            FullFilename
        );

        BREAD_CRUMB(L"%a:  2a 1 - WHILE LOOP:- START", __func__);
        MergeStrings (
            &BaseFilename,
            OptionsFilename, '\\'
        );

        BREAD_CRUMB(L"%a:  2a 2", __func__);
        if (!FileExists (Volume->RootDir, BaseFilename)) {
            BREAD_CRUMB(L"%a:  2a 2a 1 - Seek OptionsFile:- Not Found ... '%s'", __func__,
                BaseFilename
            );
        }
        else {
            BREAD_CRUMB(L"%a:  2a 2b 1 - Seek OptionsFile:- Success ... '%s'", __func__,
                BaseFilename
            );
            MY_FREE_FILE(File);
            File = AllocateZeroPool (
                sizeof (REFIT_FILE)
            );
            if (File == NULL) {
                MY_FREE_POOL(OptionsFilename);
                MY_FREE_POOL(FullFilename);
                MY_FREE_POOL(BaseFilename);

                BREAD_CRUMB(L"%a:  2a 2b 1a 1 - WHILE LOOP:- END - OUT OF MEMORY return NULL", __func__);
                LOG_DECREMENT();
                LOG_SEP(L"X");

                return NULL;
            }
            BREAD_CRUMB(L"%a:  2a 2b 2", __func__);

            Status = RefitReadFile (
                Volume->RootDir,
                BaseFilename, File, &size
            );
            BREAD_CRUMB(L"%a:  2a 2b 3", __func__);
            if (!EFI_ERROR(Status)) {
                BREAD_CRUMB(L"%a:  2a 2b 3a 1", __func__);
                FileFound = TRUE;
            }
            else {
                BREAD_CRUMB(L"%a:  2a 2b 3b 1", __func__);
                CheckError (
                    Status,
                    L"While Loading the Linux Options File"
                );
            }
            BREAD_CRUMB(L"%a:  2a 2b 4", __func__);
        }

        BREAD_CRUMB(L"%a:  2a 3", __func__);
        MY_FREE_POOL(OptionsFilename);
        MY_FREE_POOL(BaseFilename);

        BREAD_CRUMB(L"%a:  2a 4 - WHILE LOOP:- END", __func__);
        LOG_SEP(L"X");
    } // while;
    MY_FREE_POOL(FullFilename);

    BREAD_CRUMB(L"%a:  3", __func__);
    if (!FileFound) {
        BREAD_CRUMB(L"%a:  3a 1", __func__);
        // No refindplus_linux.conf or refind_linux.conf file,
        // try to pull values from /etc/fstab
        MY_FREE_FILE(File);
        File = GenerateOptionsFromEtcFstab (
            Volume
        );

        BREAD_CRUMB(L"%a:  3a 2", __func__);
        // If still NULL, try Freedesktop.org Discoverable Partitions Spec
        if (File == NULL) {
            BREAD_CRUMB(L"%a:  3a 2a 1", __func__);
            File = GenerateOptionsFromPartTypes();
        }
        BREAD_CRUMB(L"%a:  3a 3", __func__);
    } // if

    BREAD_CRUMB(L"%a:  4 - END:- return REFIT_FILE *File", __func__);
    LOG_DECREMENT();
    LOG_SEP(L"X");
    return File;
} // REFIT_FILE * ReadLinuxOptionsFile()

// Retrieve a single line of options from a Linux kernel options file
CHAR16 * GetFirstOptionsFromFile (
    IN CHAR16              *LoaderPath,
    IN REFIT_VOLUME        *Volume
) {
    UINTN                   TokenCount;
    CHAR16                **TokenList;
    CHAR16                 *Options;
    REFIT_FILE             *File;


    LOG_SEP(L"X");
    LOG_INCREMENT();
    BREAD_CRUMB(L"%a:  1 - START", __func__);
    File = ReadLinuxOptionsFile (
        LoaderPath, Volume
    );

    BREAD_CRUMB(L"%a:  2", __func__);
    Options = NULL;
    if (File != NULL) {
        BREAD_CRUMB(L"%a:  2a 1", __func__);
        TokenCount = ReadTokenLine (
            File, &TokenList
        );

        BREAD_CRUMB(L"%a:  2a 2", __func__);
        if (TokenCount > 1) {
            BREAD_CRUMB(L"%a:  2a 2a 1", __func__);
            Options = StrDuplicate (
                TokenList[1]
            );
        }

        BREAD_CRUMB(L"%a:  2a 3", __func__);
        FreeTokenLine (
            &TokenList,
            &TokenCount
        );

        BREAD_CRUMB(L"%a:  2a 4", __func__);
        MY_FREE_FILE(File);
    }

    BREAD_CRUMB(L"%a:  3 - END:- return CHAR16 *Options = '%s'", __func__,
        Options ? Options : L"NULL"
    );
    LOG_DECREMENT();
    LOG_SEP(L"X");

    return Options;
} // CHAR16 * GetOptionsFile()

// Read Config File
VOID ReadConfig (
    CHAR16 *FileName
) {
    #if REFIT_DEBUG > 0
    INTN                    RealLogLevel;
    INTN                    HighLogLevel;
    BOOLEAN                 UpdatedToken;

    static BOOLEAN          ValidInclude = TRUE;
    static BOOLEAN          FirstInclude = TRUE;
    #endif

    EFI_STATUS              Status;
    REFIT_FILE             *File;
    BOOLEAN                 DupTag;
    BOOLEAN                 DoneTool;
    BOOLEAN                 DoneManual;
    BOOLEAN                 CheckManual;
    BOOLEAN                 GotHideuiAll;
    BOOLEAN                 GotNoneHideui;
    BOOLEAN                 OutLoopHideui;
    BOOLEAN                 GotSyncTrustAll;
    BOOLEAN                 GotNoneSyncTrust;
    BOOLEAN                 OutLoopSyncTrust;
    BOOLEAN                 GotNoBootLogoAll;
    BOOLEAN                 GotNoneNoBootLogo;
    BOOLEAN                 OutLoopNoBootLogo;
    BOOLEAN                 GotGraphicsForAll;
    BOOLEAN                 GotNoneGraphicsFor;
    BOOLEAN                 OutLoopGraphicsFor;
    BOOLEAN                 DeclineSetting;
    CHAR16                **TokenList;
    CHAR16                 *Flag; // Do *NOT* Free
    UINTN                   i, j, k;
    UINTN                   TokenCount;
    UINTN                   InvalidEntries;
    INTN                    MaxLogLevel;

    static UINTN            ReadLoops = 0;
    static BOOLEAN          NotRunBefore = TRUE;


// Macros to check strings against 'Flag'
#define FLAG_X(x) MyStriCmp   (Flag, x)
#define X_FLAG(x) MyStrBegins (x, Flag)

// Macros to update some global config items
#define Q_S(x) GlobalConfig.SyncTrust            |= x
#define Q_G(x) GlobalConfig.GraphicsFor          |= x
#define Q_H(x) GlobalConfig.HideUIFlags          |= x


// Macros to update some static variables
#if REFIT_DEBUG < 1
#   define UPDATE_SOME_VARIABLES(                          \
        CurrentReadLoop, NewNotRunBefore,                  \
        NewValidInclude, NewFirstInclude                   \
    )                                                      \
        do {                                               \
            if (!OuterLoop) {                              \
                ReadLoops = (CurrentReadLoop) - 1;         \
            }                                              \
            else {                                         \
                ExitOuter();                               \
                ReadLoops = 0;                             \
            }                                              \
        } while (0)
#else
#   define RESET_MISC(                                     \
        NewNotRunBefore, NewValidInclude, NewFirstInclude  \
    )                                                      \
        do {                                               \
            NotRunBefore = (NewNotRunBefore);              \
            ValidInclude = (NewValidInclude);              \
            FirstInclude = (NewFirstInclude);              \
        } while (0)
#   define UPDATE_SOME_VARIABLES(                          \
        CurrentReadLoop, NewNotRunBefore,                  \
        NewValidInclude, NewFirstInclude                   \
    )                                                      \
        do {                                               \
            if (!OuterLoop) {                              \
                ReadLoops = (CurrentReadLoop) - 1;         \
            }                                              \
            else {                                         \
                LOG_MSG(" ... Use Default Settings ***");  \
                LOG_MSG("\n\n");                           \
                ExitOuter (ValidInclude, NotRunBefore);    \
                ReadLoops = 0;                             \
                RESET_MISC(                                \
                    (NewNotRunBefore),                     \
                    (NewValidInclude),                     \
                    (NewFirstInclude)                      \
                );                                         \
            }                                              \
        } while (0)
#endif


    // Control 'Include' Depth
    if (ReadLoops > 1) {
        ReadLoops = ReadLoops - 1;

        #if REFIT_DEBUG > 0
        if (NotRunBefore) MuteLogger = FALSE;
        LOG_MSG(
            "%s  ** Ignore Tertiary Config ... %s",
            OffsetNext, FileName
        );
        ValidInclude = FALSE;
        // DA-TAG: No 'TRUE' Flag
        #endif

        return;
    }
    ReadLoops = ReadLoops + 1;

    #if REFIT_DEBUG > 0
    if (NotRunBefore) MuteLogger = FALSE;
    if (!OuterLoop) {
        UpdatedToken = FALSE;
    }
    else {
        LOG_MSG("R E A D   C O N F I G   T O K E N S");
    }
    if (NotRunBefore) MuteLogger =  TRUE;
    #endif

    if (OuterLoop) {
        GlobalConfig.GraphicsFor = GRAPHICS_FOR_OSX;
    }

    if (!FileExists (SelfDir, FileName)) {
        #if REFIT_DEBUG > 0
        ValidInclude = FALSE;
        if (NotRunBefore) MuteLogger = FALSE;
        LOG_MSG("%s", OffsetNext);
        if (!OuterLoop) {
            LOG_MSG("  - ");
            Flag = L"";
        }
        else {
            LOG_MSG("*** ");
            Flag = L"Configuration";
        }
        LOG_MSG("WARN: %sFile *NOT* Found", Flag);
        #endif

        UPDATE_SOME_VARIABLES(ReadLoops, FALSE, TRUE, TRUE);

        return;
    }

    File = AllocateZeroPool (
        sizeof (REFIT_FILE)
    );
    if (File == NULL) {
        return;
    }

    Status = RefitReadFile (
        SelfDir, FileName,
        File, &i
    );
    if (EFI_ERROR(Status)) {
        #if REFIT_DEBUG > 0
        if (NotRunBefore) MuteLogger = FALSE;
        LOG_MSG("%s", OffsetNext);
        if (!OuterLoop) {
            ValidInclude = FALSE;
            LOG_MSG("  - ");
        }
        else {
            LOG_MSG("*** ");
        }
        LOG_MSG(
            "WARN: Invalid Configuration File ... Abort File Load",
            OffsetNext
        );
        #endif

        UPDATE_SOME_VARIABLES(ReadLoops, FALSE, TRUE, TRUE);

        return;
    }

    CheckManual        = DoneManual         = FALSE;
    GotNoneHideui      = OutLoopHideui      = FALSE;
    GotNoneSyncTrust   = OutLoopSyncTrust   = FALSE;
    GotNoneNoBootLogo  = OutLoopNoBootLogo  = FALSE;
    GotNoneGraphicsFor = OutLoopGraphicsFor = FALSE;
    #if REFIT_DEBUG > 0
    if (!OuterLoop) {
        CheckManual = TRUE;
    }
    #endif

    MaxLogLevel = (
        !ForensicLogging
    ) ? LOGLEVELMAX : LOGLEVELMAX + 1;

    while (1) {
        TokenCount = ReadTokenLine (
            File, &TokenList
        );
        if (TokenCount == 0) {
            FreeTokenLine (
                &TokenList,
                &TokenCount
            );

            break;
        }

        if (MyStriCmp (TokenList[0], L"timeout")) {
            #if REFIT_DEBUG > 0
            if (!OuterLoop) {
                UpdatedToken = LogUpdate (
                    TokenList[0], NotRunBefore, TRUE
                );
            }
            #endif

            // DA-TAG: Signed integer as can have negative value
            HandleSignedInt (
                TokenList, TokenCount,
                &(GlobalConfig.Timeout)
            );

            GlobalConfig.DirectBoot = (
                GlobalConfig.Timeout < 0
            ) ? TRUE : FALSE;
        }
        else if (
            !GotNoneHideui &&
            MyStriCmp (TokenList[0], L"hideui")
        ) {
            if (!OuterLoop && !OutLoopHideui) {
                #if REFIT_DEBUG > 0
                UpdatedToken = LogUpdate (
                    TokenList[0], NotRunBefore, TRUE
                );
                #endif

                // DA-TAG: Allows reset/override in 'included' config files
                OutLoopHideui            =             TRUE;
                GlobalConfig.HideUIFlags = HIDEUI_FLAG_NONE;
            }

            GotHideuiAll = FALSE;

            for (i = 1; i < TokenCount; i++) {
                Flag = TokenList[i];

                if (FLAG_X(L"none")) {
                    // DA-TAG: Required despite earlier reset
                    //         This will always be used if in token list
                    GotNoneHideui            =             TRUE;
                    GlobalConfig.HideUIFlags = HIDEUI_FLAG_NONE;

                    break;
                }

                if (!GotHideuiAll) {
                    // DA-TAG: Arranged as so to prioritise 'none' above
                    if (FLAG_X(L"all")) {
                        GotHideuiAll             =            TRUE;
                        GlobalConfig.HideUIFlags = HIDEUI_FLAG_ALL;
                    }
                    else {
                        if (0);
                        // MyStriCmp (Flag, x) ... GlobalConfig.HideUIFlags |= x
                        else if (FLAG_X(L"label"     )) Q_H(HIDEUI_FLAG_LABEL     );
                        else if (FLAG_X(L"hints"     )) Q_H(HIDEUI_FLAG_HINTS     );
                        else if (FLAG_X(L"banner"    )) Q_H(HIDEUI_FLAG_BANNER    );
                        else if (FLAG_X(L"hwtest"    )) Q_H(HIDEUI_FLAG_HWTEST    );
                        else if (FLAG_X(L"arrows"    )) Q_H(HIDEUI_FLAG_ARROWS    );
                        else if (FLAG_X(L"editor"    )) Q_H(HIDEUI_FLAG_EDITOR    );
                        else if (FLAG_X(L"badges"    )) Q_H(HIDEUI_FLAG_BADGES    );
                        else if (FLAG_X(L"safemode"  )) Q_H(HIDEUI_FLAG_SAFEMODE  );
                        else if (FLAG_X(L"singleuser")) Q_H(HIDEUI_FLAG_SINGLEUSER);
                        else BadFlag (Flag, TokenList[0], NotRunBefore);
                    }
                }
            } // for
        }
        else if (
            !GotNoneGraphicsFor &&
            MyStriCmp (TokenList[0], L"use_graphics_for")
        ) {
            if (!OutLoopGraphicsFor) {
                // DA-TAG: Reset Current Setting
                GlobalConfig.GraphicsFor = GRAPHICS_FOR_NONE;

                if (!OuterLoop) {
                    OutLoopGraphicsFor = TRUE;

                    #if REFIT_DEBUG > 0
                    UpdatedToken = LogUpdate (
                        TokenList[0], NotRunBefore, TRUE
                    );
                    #endif
                }
            }

            if (TokenCount == 2 ||
                (
                    TokenCount > 2 &&
                    !MyStriCmp (TokenList[1], L"+")
                )
            ) {
                GlobalConfig.GraphicsFor = GRAPHICS_FOR_NONE;
            }

            if (TokenCount > 1) {
                GotGraphicsForAll = FALSE;
            }
            else {
                GotGraphicsForAll        =                    TRUE;
                GlobalConfig.GraphicsFor = GRAPHICS_FOR_EVERYTHING;
            }

            for (i = 1; i < TokenCount; i++) {
                Flag = TokenList[i];
                if (FLAG_X(L"none")) {
                    // DA-TAG: Required despite earlier resets
                    //         Takes precedence if in token list
                    GotNoneGraphicsFor       =              TRUE;
                    GlobalConfig.GraphicsFor = GRAPHICS_FOR_NONE;
                    break;
                }

                if (!GotGraphicsForAll) {
                    // DA-TAG: Arranged as so to prioritise 'none' above
                    if (FLAG_X(L"everything")) {
                        GotGraphicsForAll        =                    TRUE;
                        GlobalConfig.GraphicsFor = GRAPHICS_FOR_EVERYTHING;
                    }
                    else {
                        if (0);
                        // MyStriCmp (Flag, x) ... GlobalConfig.GraphicsFor |= x
                        else if (FLAG_X(L"osx"     )) Q_G(GRAPHICS_FOR_OSX     );
                        else if (FLAG_X(L"grub"    )) Q_G(GRAPHICS_FOR_GRUB    );
                        else if (FLAG_X(L"tools"   )) Q_G(GRAPHICS_FOR_TOOLS   );
                        else if (FLAG_X(L"linux"   )) Q_G(GRAPHICS_FOR_LINUX   );
                        else if (FLAG_X(L"elilo"   )) Q_G(GRAPHICS_FOR_ELILO   );
                        else if (FLAG_X(L"clover"  )) Q_G(GRAPHICS_FOR_CLOVER  );
                        else if (FLAG_X(L"systemd" )) Q_G(GRAPHICS_FOR_SYSTEMD );
                        else if (FLAG_X(L"windows" )) Q_G(GRAPHICS_FOR_WINDOWS );
                        else if (FLAG_X(L"opencore")) Q_G(GRAPHICS_FOR_OPENCORE);
                    }
                }
            } // for
        }
        else if (
            !GotNoneSyncTrust &&
            MyStriCmp (TokenList[0], L"sync_trust")
        ) {
            #if REFIT_DEBUG > 0
            if (!OuterLoop && !OutLoopSyncTrust) {
                UpdatedToken = LogUpdate (
                    TokenList[0], NotRunBefore, TRUE
                );
            }
            #endif

            GotSyncTrustAll = FALSE;
            if (!OuterLoop && !OutLoopSyncTrust) {
                // DA-TAG: Allows reset/override in 'included' config files
                OutLoopSyncTrust       =               TRUE;
                GlobalConfig.SyncTrust = ENFORCE_TRUST_NONE;
            }

            for (i = 1; i < TokenCount; i++) {
                Flag = TokenList[i];
                if (FLAG_X(L"none")) {
                    // DA-TAG: Required despite earlier reset
                    //         This will always be used if in token list
                    GotNoneSyncTrust       =               TRUE;
                    GlobalConfig.SyncTrust = ENFORCE_TRUST_NONE;
                    break;
                }

                if (!GotSyncTrustAll) {
                    // DA-TAG: Arranged as so to prioritise 'none' above
                    if (FLAG_X(L"every")) {
                        GotSyncTrustAll        =                TRUE;
                        GlobalConfig.SyncTrust = ENFORCE_TRUST_EVERY;
                    }
                    else {
                        if (0);
                        // MyStriCmp (Flag, x) ... GlobalConfig.SyncTrust |= x
                        else if (FLAG_X(L"macos"   )) Q_S(ENFORCE_TRUST_MACOS   );
                        else if (FLAG_X(L"linux"   )) Q_S(ENFORCE_TRUST_LINUX   );
                        else if (FLAG_X(L"windows" )) Q_S(ENFORCE_TRUST_WINDOWS );
                        else if (FLAG_X(L"opencore")) Q_S(ENFORCE_TRUST_OPENCORE);
                        else if (FLAG_X(L"clover"  )) Q_S(ENFORCE_TRUST_CLOVER  );
                        else if (FLAG_X(L"similar" )) Q_S(ENFORCE_TRUST_OTHERS  );
                        else if (FLAG_X(L"verify"  )) Q_S(REQUIRE_TRUST_VERIFY  );
                        else BadFlag (Flag, TokenList[0], NotRunBefore);
                    }
                }
            } // for
        }
        else if (
            MyStriCmp (TokenList[0], L"icons_dir")
        ) {
            #if REFIT_DEBUG > 0
            if (!OuterLoop) {
                UpdatedToken = LogUpdate (
                    TokenList[0], NotRunBefore, TRUE
                );
            }
            #endif

            HandleString (
                TokenList, TokenCount,
                &(GlobalConfig.IconsDir)
            );
        }
        else if (
            MyStriCmp (TokenList[0], L"scanfor")
        ) {
            #if REFIT_DEBUG > 0
            if (!OuterLoop) {
                UpdatedToken = LogUpdate (
                    TokenList[0], NotRunBefore, TRUE
                );
            }
            #endif

            for (i = 0; i < NUM_SCAN_OPTIONS; i++) {
                GlobalConfig.ScanFor[i] = (
                    i < TokenCount
                ) ? TokenList[i][0] : ' ';
            } // for
        }
        else if (
            TokenCount == 2 &&
            MyStriCmp (TokenList[0], L"log_level")
        ) {
            // Skip in REL Build
#if REFIT_DEBUG > 0
            if (!OuterLoop) {
                UpdatedToken = LogUpdate (
                    TokenList[0], NotRunBefore, TRUE
                );
            }

            // DA-TAG: Signed integer as *MAY* have negative value input
            HandleSignedInt (
                TokenList, TokenCount,
                &LogLevelConfig
            );

            GlobalConfig.LogLevel = LogLevelConfig;

            // Sanitise Levels
            if (0);
            else if (GlobalConfig.LogLevel < LOGLEVELOFF) GlobalConfig.LogLevel = LOGLEVELOFF;
            else if (GlobalConfig.LogLevel > MaxLogLevel) GlobalConfig.LogLevel = MaxLogLevel;
#endif
        }
        else if (
            MyStriCmp (TokenList[0], L"also_scan_dirs")
        ) {
            #if REFIT_DEBUG > 0
            if (!OuterLoop) {
                UpdatedToken = LogUpdate (
                    TokenList[0], NotRunBefore, TRUE
                );
            }
            #endif

            HandleStrings (
                TokenList, TokenCount,
                &(GlobalConfig.AlsoScan)
            );
        }
        else if (
            MyStriCmp (TokenList[0], L"also_scan_tool_dirs")
        ) {
            #if REFIT_DEBUG > 0
            if (!OuterLoop) {
                UpdatedToken = LogUpdate (
                    TokenList[0], NotRunBefore, TRUE
                );
            }
            #endif

            HandleStrings (
                TokenList, TokenCount,
                &(GlobalConfig.ToolLocationsExtra)
            );
        }
        else if (
            MyStriCmp (TokenList[0], L"dont_scan_volumes")
        ) {
            #if REFIT_DEBUG > 0
            if (!OuterLoop) {
                UpdatedToken = LogUpdate (
                    TokenList[0], NotRunBefore, TRUE
                );
            }
            #endif

            // Note: Do not use HandleStrings() as it modifies slashes.
            //       However, such might be present in the volume name.
            MY_FREE_POOL(GlobalConfig.DontScanVolumes);
            for (i = 1; i < TokenCount; i++) {
                MergeStrings (
                    &GlobalConfig.DontScanVolumes,
                    TokenList[i], L','
                );
            }
        }
        else if (
            MyStriCmp (TokenList[0], L"dont_scan_dirs")
        ) {
            #if REFIT_DEBUG > 0
            if (!OuterLoop) {
                UpdatedToken = LogUpdate (
                    TokenList[0], NotRunBefore, TRUE
                );
            }
            #endif

            // DA-TAG: Synced With Defaults Later
            HandleStrings (
                TokenList, TokenCount,
                &(GlobalConfig.DontScanDirs)
            );
        }
        else if (
            MyStriCmp (TokenList[0], L"dont_scan_files")
        ) {
            #if REFIT_DEBUG > 0
            if (!OuterLoop) {
                UpdatedToken = LogUpdate (
                    TokenList[0], NotRunBefore, TRUE
                );
            }
            #endif

            // DA-TAG: Synced With Defaults Later
            HandleStrings (
                TokenList, TokenCount,
                &(GlobalConfig.DontScanFiles)
            );
        }
        else if (
            MyStriCmp (TokenList[0], L"dont_scan_tools")
        ) {
            #if REFIT_DEBUG > 0
            if (!OuterLoop) {
                UpdatedToken = LogUpdate (
                    TokenList[0], NotRunBefore, TRUE
                );
            }
            #endif

            HandleStrings (
                TokenList, TokenCount,
                &(GlobalConfig.DontScanTools)
            );
        }
        else if (
            MyStriCmp (TokenList[0], L"dont_scan_firmware")
        ) {
            #if REFIT_DEBUG > 0
            if (!OuterLoop) {
                UpdatedToken = LogUpdate (
                    TokenList[0], NotRunBefore, TRUE
                );
            }
            #endif

            HandleStrings (
                TokenList, TokenCount,
                &(GlobalConfig.DontScanFirmware)
            );
        }
        else if (
            MyStriCmp (TokenList[0], L"use_nvram")
        ) {
            #if REFIT_DEBUG > 0
            if (!OuterLoop) {
                UpdatedToken = LogUpdate (
                    TokenList[0], NotRunBefore, TRUE
                );
            }
            #endif

            GlobalConfig.UseNvram = HandleBoolean (TokenList, TokenCount);
        }
        else if (
            MyStriCmp (TokenList[0], L"disable_rescan_dxe")
        ) {
            #if REFIT_DEBUG > 0
            if (!OuterLoop) {
                UpdatedToken = LogUpdate (
                    TokenList[0], NotRunBefore, TRUE
                );
            }
            #endif

            DeclineSetting = HandleBoolean (TokenList, TokenCount);
            GlobalConfig.RescanDXE = (DeclineSetting) ? FALSE : TRUE;

            if (AppleFirmware) {
                // Override default disabled setting on Mac
                BaseRescanDXE = GlobalConfig.RescanDXE;
            }
        }
        else if (
            TokenCount == 2 &&
            MyStriCmp (TokenList[0], L"sync_nvram")
        ) {
            #if REFIT_DEBUG > 0
            if (!OuterLoop) {
                UpdatedToken = LogUpdate (
                    TokenList[0], NotRunBefore, TRUE
                );
            }
            #endif

            HandleUnsignedInt (
                TokenList, TokenCount,
                &(GlobalConfig.SyncNVram)
            );
        }
        else if (
            MyStriCmp (TokenList[0], L"scan_driver_dirs")
        ) {
            #if REFIT_DEBUG > 0
            if (!OuterLoop) {
                UpdatedToken = LogUpdate (
                    TokenList[0], NotRunBefore, TRUE
                );
            }
            #endif

            HandleStrings (
                TokenList, TokenCount,
                &(GlobalConfig.DriverDirs)
            );
        }
        else if (
            MyStriCmp (TokenList[0], L"showtools")
        ) {
            #if REFIT_DEBUG > 0
            if (!OuterLoop) {
                UpdatedToken = LogUpdate (
                    TokenList[0], NotRunBefore, TRUE
                );
            }
            #endif

            // DA-TAG: Resetting HiddenTags here looks strange but is valid
            //         Artificial default of 'TRUE' was a misconfig exit option
            //         This sets the real default of 'FALSE' if 'showtools' is set
            if (GlobalConfig.HiddenTags) {
                GlobalConfig.HiddenTags = FALSE;
            }

            // Clear Showtools List
            SetShowTools = TRUE;
            for (j = 0; j < NUM_TOOLS; j++) {
                if (GlobalConfig.ShowTools[j] == TAG_BASE) break;
                GlobalConfig.ShowTools[j] = TAG_BASE;
            } // for

            DoneTool = FALSE;
            InvalidEntries = 0;
            i = j = 0;
            while (1) { // OUTER
                // DA-TAG: Start Index is 1 Here
                //         'i' for LIM_TOOLS and TokenCount
                i += 1;

                if (i >= TokenCount ||
                    i >= (LIM_TOOLS + InvalidEntries)
                ) {
                    // Break Loop
                    break;  // OUTER
                }

                // Set Showtools Index
                j = (
                    DoneTool
                ) ? j + 1 : 0;

                // Check for Duplicate Entries
                k = 0;
                DupTag = FALSE;
                Flag = TokenList[i];
                while (1) { // INNER
                    if (k >= NUM_TOOLS            ||
                        k >= TokenCount           ||
                        GlobalConfig.ShowTools[k] == TAG_BASE
                    ) {
                        // Break Loop
                        break;  // INNER
                    }

                    if (0);
                    // MyStrBegins (x, Flag) ... GlobalConfig.ShowTools[k] == x
                    else if (X_FLAG(L"mok_tool"        ) && C_S(TAG_MOK,          k)) DupTag = TRUE;
                    else if (X_FLAG(L"exit"            ) && C_S(TAG_EXIT,         k)) DupTag = TRUE;
                    else if (X_FLAG(L"about"           ) && C_S(TAG_ABOUT,        k)) DupTag = TRUE;
                    else if (X_FLAG(L"shell"           ) && C_S(TAG_SHELL,        k)) DupTag = TRUE;
                    else if (X_FLAG(L"gdisk"           ) && C_S(TAG_GDISK,        k)) DupTag = TRUE;
                    else if (X_FLAG(L"reboot"          ) && C_S(TAG_REBOOT,       k)) DupTag = TRUE;
                    else if (X_FLAG(L"gptsync"         ) && C_S(TAG_GPTSYNC,      k)) DupTag = TRUE;
                    else if (X_FLAG(L"memtest"         ) && C_S(TAG_MEMTEST,      k)) DupTag = TRUE;
                    else if (X_FLAG(L"install"         ) && C_S(TAG_INSTALL,      k)) DupTag = TRUE;
                    else if (X_FLAG(L"netboot"         ) && C_S(TAG_NETBOOT,      k)) DupTag = TRUE;
                    else if (X_FLAG(L"shutdown"        ) && C_S(TAG_SHUTDOWN,     k)) DupTag = TRUE;
                    else if (X_FLAG(L"firmware"        ) && C_S(TAG_FIRMWARE,     k)) DupTag = TRUE;
                    else if (X_FLAG(L"fwupdate"        ) && C_S(TAG_FWUPDATE,     k)) DupTag = TRUE;
                    else if (X_FLAG(L"bootorder"       ) && C_S(TAG_BOOTORDER,    k)) DupTag = TRUE;
                    else if (X_FLAG(L"csr_rotate"      ) && C_S(TAG_CSR_ROTATE,   k)) DupTag = TRUE;
                    else if (X_FLAG(L"clean_nvram"     ) && C_S(TAG_CLEAN_NVRAM,  k)) DupTag = TRUE;
                    else if (X_FLAG(L"windows_recovery") && C_S(TAG_RECOVERY_WIN, k)) DupTag = TRUE;
                    else if (X_FLAG(L"apple_recovery"  ) && C_S(TAG_RECOVERY_MAC, k)) DupTag = TRUE;
                    else if (X_FLAG(L"hidden_tags"     ) && C_S(TAG_HIDDEN,       k)) DupTag = TRUE;

                    if (DupTag) {
                        Flag = L"Duplicate";

                        break;  // INNER
                    }

                    // Iterate counter
                    k += 1;
                } // while {Infinite} ... INNER

                if (0);
                // MyStrBegins (x, Flag) ... GlobalConfig.ShowTools[j] = x
                else if (X_FLAG(L"mok_tool"        )) E_S(TAG_MOK,          j );
                else if (X_FLAG(L"exit"            )) E_S(TAG_EXIT,         j );
                else if (X_FLAG(L"about"           )) E_S(TAG_ABOUT,        j );
                else if (X_FLAG(L"shell"           )) E_S(TAG_SHELL,        j );
                else if (X_FLAG(L"gdisk"           )) E_S(TAG_GDISK,        j );
                else if (X_FLAG(L"reboot"          )) E_S(TAG_REBOOT,       j );
                else if (X_FLAG(L"gptsync"         )) E_S(TAG_GPTSYNC,      j );
                else if (X_FLAG(L"memtest"         )) E_S(TAG_MEMTEST,      j );
                else if (X_FLAG(L"install"         )) E_S(TAG_INSTALL,      j );
                else if (X_FLAG(L"netboot"         )) E_S(TAG_NETBOOT,      j );
                else if (X_FLAG(L"shutdown"        )) E_S(TAG_SHUTDOWN,     j );
                else if (X_FLAG(L"firmware"        )) E_S(TAG_FIRMWARE,     j );
                else if (X_FLAG(L"fwupdate"        )) E_S(TAG_FWUPDATE,     j );
                else if (X_FLAG(L"bootorder"       )) E_S(TAG_BOOTORDER,    j );
                else if (X_FLAG(L"csr_rotate"      )) E_S(TAG_CSR_ROTATE,   j );
                else if (X_FLAG(L"clean_nvram"     )) E_S(TAG_CLEAN_NVRAM,  j );
                else if (X_FLAG(L"windows_recovery")) E_S(TAG_RECOVERY_WIN, j );
                else if (X_FLAG(L"apple_recovery"  )) E_S(TAG_RECOVERY_MAC, j );
                else if (X_FLAG(L"hidden_tags"     )) {
                    E_S(TAG_HIDDEN, j);
                    GlobalConfig.HiddenTags = TRUE;
                }
                else {
                    #if REFIT_DEBUG > 0
                    MuteLogger = FALSE;
                    LOG_MSG(
                        "%s!!! %s Item in 'showtools' List:- '%s'",
                        OffsetNext,
                        (DupTag) ? Flag : L"Invalid",
                        TokenList[i]
                    );
                    MuteLogger = TRUE;
                    #endif

                    // Handle Showtools Index
                    j = (
                        DoneTool
                    ) ? j - 1 : 0;

                    // Increment Invalid Entry Count
                    InvalidEntries += 1;

                    // Skip 'DoneTool' Update
                    // In case this is the first entry
                    continue;  // OUTER
                }

                // Update 'DoneTool' if false
                if (!DoneTool) {
                    DoneTool = TRUE;
                }
            } // while {Infinite} ... OUTER
        }
        else if (
            MyStriCmp (TokenList[0], L"banner")
        ) {
            #if REFIT_DEBUG > 0
            if (!OuterLoop) {
                UpdatedToken = LogUpdate (
                    TokenList[0], NotRunBefore, TRUE
                );
            }
            #endif

            HandleString (
                TokenList, TokenCount,
                &(GlobalConfig.BannerFileName)
            );
        }
        else if (
            TokenCount == 2 &&
            MyStriCmp (TokenList[0], L"banner_scale")
        ) {
            #if REFIT_DEBUG > 0
            if (!OuterLoop) {
                UpdatedToken = LogUpdate (
                    TokenList[0], NotRunBefore, TRUE
                );
            }
            #endif

            Flag = TokenList[1];
            // MyStriCmp (Flag, x)
            if (FLAG_X(L"noscale")) {
                GlobalConfig.BannerScale = BANNER_NOSCALE;
            }
            else if (
                FLAG_X(L"fillscreen") ||
                FLAG_X(L"fullscreen")
            ) {
                GlobalConfig.BannerScale = BANNER_FILLSCREEN;
            }
            else {
                BadFlag (Flag, TokenList[0], NotRunBefore);
            }
        }
        else if (
            TokenCount == 2 &&
            MyStriCmp (TokenList[0], L"small_icon_size")
        ) {
            #if REFIT_DEBUG > 0
            if (!OuterLoop) {
                UpdatedToken = LogUpdate (
                    TokenList[0], NotRunBefore, TRUE
                );
            }
            #endif

            HandleUnsignedInt (
                TokenList, TokenCount, &i
            );
            if (i >= 32) {
                GlobalConfig.IconSizes[ICON_SIZE_SMALL] = i;
            }
        }
        else if (
            TokenCount == 2 &&
            MyStriCmp (TokenList[0], L"big_icon_size")
        ) {
            #if REFIT_DEBUG > 0
            if (!OuterLoop) {
                UpdatedToken = LogUpdate (
                    TokenList[0], NotRunBefore, TRUE
                );
            }
            #endif

            HandleUnsignedInt (
                TokenList, TokenCount, &i
            );
            if (i >= 32) {
                GlobalConfig.IconSizes[ICON_SIZE_BIG]   = i;
                GlobalConfig.IconSizes[ICON_SIZE_BADGE] = i / 4;
            }
        }
        else if (
            MyStriCmp (TokenList[0], L"selection_small")
        ) {
            #if REFIT_DEBUG > 0
            if (!OuterLoop) {
                UpdatedToken = LogUpdate (
                    TokenList[0], NotRunBefore, TRUE
                );
            }
            #endif

            HandleString (
                TokenList, TokenCount,
                &(GlobalConfig.SelectionSmallFileName)
            );
        }
        else if (
            MyStriCmp (TokenList[0], L"selection_big")
        ) {
            #if REFIT_DEBUG > 0
            if (!OuterLoop) {
                UpdatedToken = LogUpdate (
                    TokenList[0], NotRunBefore, TRUE
                );
            }
            #endif

            HandleString (
                TokenList, TokenCount,
                &(GlobalConfig.SelectionBigFileName)
            );
        }
        else if (
            MyStriCmp (TokenList[0], L"default_selection")
        ) {
            #if REFIT_DEBUG > 0
            if (!OuterLoop) {
                UpdatedToken = LogUpdate (
                    TokenList[0], NotRunBefore, TRUE
                );
            }
            #endif

            MY_FREE_POOL(GlobalConfig.DefaultSelection);
            if (TokenCount == 4) {
                SetDefaultByTime (
                    TokenList, &(GlobalConfig.DefaultSelection)
                );
            }
            else {
                HandleString (
                    TokenList, TokenCount,
                    &(GlobalConfig.DefaultSelection)
                );
            }
        }
        else if (
            (
                TokenCount == 2 || TokenCount == 3
            ) && MyStriCmp (TokenList[0], L"resolution")
        ) {
            #if REFIT_DEBUG > 0
            if (!OuterLoop) {
                UpdatedToken = LogUpdate (
                    TokenList[0], NotRunBefore, TRUE
                );
            }
            #endif

            if (MyStriCmp(TokenList[1], L"max")) {
                // DA-TAG: Treat 'max' as undefined being the default
                UserDefinedRez = FALSE;
                // DA-TAG: Has been set to 0 so as to ignore the 'max' setting
                //GlobalConfig.RequestedScreenWidth  = MAX_RES_CODE;
                //GlobalConfig.RequestedScreenHeight = MAX_RES_CODE;
                GlobalConfig.RequestedScreenWidth  = 0;
                GlobalConfig.RequestedScreenHeight = 0;
            }
            else {
                UserDefinedRez = TRUE;
                GlobalConfig.RequestedScreenWidth  = Atoi(TokenList[1]);
                GlobalConfig.RequestedScreenHeight = (TokenCount == 3)
                    ? Atoi(TokenList[2]) : 0;
            }
        }
        else if (
            MyStriCmp (TokenList[0], L"screensaver")
        ) {
            #if REFIT_DEBUG > 0
            if (!OuterLoop) {
                UpdatedToken = LogUpdate (
                    TokenList[0], NotRunBefore, TRUE
                );
            }
            #endif

            // DA-TAG: Signed integer as can have negative value
            HandleSignedInt (
                TokenList, TokenCount,
                &(GlobalConfig.ScreensaverTime)
            );
        }
        else if (
            TokenCount == 2 &&
            MyStriCmp (TokenList[0], L"font")
        ) {
            #if REFIT_DEBUG > 0
            if (!OuterLoop) {
                UpdatedToken = LogUpdate (
                    TokenList[0], NotRunBefore, TRUE
                );
            }
            #endif

            egLoadFont (TokenList[1]);
        }
        else if (
            MyStriCmp (TokenList[0], L"textonly")
        ) {
            #if REFIT_DEBUG > 0
            if (!OuterLoop) {
                UpdatedToken = LogUpdate (
                    TokenList[0], NotRunBefore, TRUE
                );
            }
            #endif

            GlobalConfig.TextOnly = HandleBoolean (
                TokenList, TokenCount
            );
        }
        else if (
            MyStriCmp (TokenList[0], L"textmode")
        ) {
            #if REFIT_DEBUG > 0
            if (!OuterLoop) {
                UpdatedToken = LogUpdate (
                    TokenList[0], NotRunBefore, TRUE
                );
            }
            #endif

            HandleUnsignedInt (
                TokenList, TokenCount,
                &(GlobalConfig.RequestedTextMode)
            );
        }
        else if (
            MyStriCmp (TokenList[0], L"scan_all_linux_kernels")
        ) {
            #if REFIT_DEBUG > 0
            if (!OuterLoop) {
                UpdatedToken = LogUpdate (
                    TokenList[0], NotRunBefore, TRUE
                );
            }
            #endif

            GlobalConfig.ScanAllLinux = HandleBoolean (
                TokenList, TokenCount
            );
        }
        else if (
            MyStriCmp (TokenList[0], L"fold_linux_kernels")
        ) {
            #if REFIT_DEBUG > 0
            if (!OuterLoop) {
                UpdatedToken = LogUpdate (
                    TokenList[0], NotRunBefore, TRUE
                );
            }
            #endif

            GlobalConfig.FoldLinuxKernels = HandleBoolean (
                TokenList, TokenCount
            );
        }
        else if (
            MyStriCmp (TokenList[0], L"linux_prefixes")
        ) {
            #if REFIT_DEBUG > 0
            if (!OuterLoop) {
                UpdatedToken = LogUpdate (
                    TokenList[0], NotRunBefore, TRUE
                );
            }
            #endif

            HandleStrings (
                TokenList, TokenCount,
                &(GlobalConfig.LinuxPrefixes)
            );
        }
        else if (
            MyStriCmp (TokenList[0], L"csr_values")
        ) {
            #if REFIT_DEBUG > 0
            if (!OuterLoop) {
                UpdatedToken = LogUpdate (
                    TokenList[0], NotRunBefore, TRUE
                );
            }
            #endif

            HandleHexes (
                TokenList, TokenCount,
                CSR_MAX_LEGAL_VALUE, &(GlobalConfig.CsrValues)
            );
        }
        else if (
            TokenCount == 4 &&
            MyStriCmp (TokenList[0], L"screen_rgb")
        ) {
            #if REFIT_DEBUG > 0
            if (!OuterLoop) {
                UpdatedToken = LogUpdate (
                    TokenList[0], NotRunBefore, TRUE
                );
            }
            #endif

            // DA-TAG: Consider handling hex input?
            //         KISS ... Stick with integers
            GlobalConfig.ScreenR = Atoi(TokenList[1]);
            GlobalConfig.ScreenG = Atoi(TokenList[2]);
            GlobalConfig.ScreenB = Atoi(TokenList[3]);

            // Record whether a valid custom screen BG is specified
            GlobalConfig.CustomScreenBG = (
                GlobalConfig.ScreenR >= 0 && GlobalConfig.ScreenR <= 255 &&
                GlobalConfig.ScreenG >= 0 && GlobalConfig.ScreenG <= 255 &&
                GlobalConfig.ScreenB >= 0 && GlobalConfig.ScreenB <= 255
            );
        }
        else if (
            MyStriCmp (TokenList[0], L"enable_mouse")
        ) {
            #if REFIT_DEBUG > 0
            if (!OuterLoop) {
                UpdatedToken = LogUpdate (
                    TokenList[0], NotRunBefore, TRUE
                );
            }
            #endif

            GlobalConfig.EnableMouse = HandleBoolean (
                TokenList, TokenCount
            );
        }
        else if (
            MyStriCmp (TokenList[0], L"enable_touch")
        ) {
            #if REFIT_DEBUG > 0
            if (!OuterLoop) {
                UpdatedToken = LogUpdate (
                    TokenList[0], NotRunBefore, TRUE
                );
            }
            #endif

            GlobalConfig.EnableTouch = HandleBoolean (
                TokenList, TokenCount
            );
        }
        else if (
            MyStriCmp (TokenList[0], L"persist_boot_args")
        ) {
            #if REFIT_DEBUG > 0
            if (!OuterLoop) {
                UpdatedToken = LogUpdate (
                    TokenList[0], NotRunBefore, TRUE
                );
            }
            #endif

            GlobalConfig.PersistBootArgs = HandleBoolean (
                TokenList, TokenCount
            );
        }
        else if (
            MyStriCmp (TokenList[0], L"disable_set_consolegop") ||
            MyStriCmp (TokenList[0], L"provide_console_gop"   )
        ) {
            #if REFIT_DEBUG > 0
            if (!OuterLoop) {
                UpdatedToken = LogUpdate (
                    TokenList[0], NotRunBefore, TRUE
                );
            }
            #endif

            DeclineSetting = HandleBoolean (TokenList, TokenCount);
            if (MyStriCmp (TokenList[0], L"disable_set_consolegop")) {
                GlobalConfig.SetConsoleGOP = (DeclineSetting) ? FALSE : TRUE;
            }
            else {
                // DA_TAG: Duplication Purely to Accomodate Deprecation
                //         Change top level 'substring' check when dropped
                GlobalConfig.SetConsoleGOP = DeclineSetting;
            }
        }
        else if (
            MyStriCmp (TokenList[0], L"transient_boot"      ) ||
            MyStriCmp (TokenList[0], L"ignore_previous_boot")
        ) {
            #if REFIT_DEBUG > 0
            if (!OuterLoop) {
                UpdatedToken = LogUpdate (
                    TokenList[0], NotRunBefore, TRUE
                );
            }
            #endif

            // DA_TAG: Accomodate Deprecation
            GlobalConfig.TransientBoot = HandleBoolean (
                TokenList, TokenCount
            );
        }
        else if (
            MyStriCmp (TokenList[0], L"hidden_icons_ignore") ||
            MyStriCmp (TokenList[0], L"ignore_hidden_icons")
        ) {
            #if REFIT_DEBUG > 0
            if (!OuterLoop) {
                UpdatedToken = LogUpdate (
                    TokenList[0], NotRunBefore, TRUE
                );
            }
            #endif

            // DA_TAG: Accomodate Deprecation
            GlobalConfig.HiddenIconsIgnore = HandleBoolean (
                TokenList, TokenCount
            );
        }
        else if (
            MyStriCmp (TokenList[0], L"hidden_icons_external") ||
            MyStriCmp (TokenList[0], L"external_hidden_icons")
        ) {
            #if REFIT_DEBUG > 0
            if (!OuterLoop) {
                UpdatedToken = LogUpdate (
                    TokenList[0], NotRunBefore, TRUE
                );
            }
            #endif

            // DA_TAG: Accomodate Deprecation
            GlobalConfig.HiddenIconsExternal = HandleBoolean (
                TokenList, TokenCount
            );
        }
        else if (
            MyStriCmp (TokenList[0], L"hidden_icons_prefer") ||
            MyStriCmp (TokenList[0], L"prefer_hidden_icons")
        ) {
            #if REFIT_DEBUG > 0
            if (!OuterLoop) {
                UpdatedToken = LogUpdate (
                    TokenList[0], NotRunBefore, TRUE
                );
            }
            #endif

            // DA_TAG: Accomodate Deprecation
            GlobalConfig.HiddenIconsPrefer = HandleBoolean (
                TokenList, TokenCount
            );
        }
        else if (
            MyStriCmp (TokenList[0], L"renderer_text") ||
            MyStriCmp (TokenList[0], L"text_renderer")
        ) {
            #if REFIT_DEBUG > 0
            if (!OuterLoop) {
                UpdatedToken = LogUpdate (
                    TokenList[0], NotRunBefore, TRUE
                );
            }
            #endif

            // DA_TAG: Accomodate Deprecation
            GlobalConfig.UseTextRenderer = HandleBoolean (
                TokenList, TokenCount
            );
        }
        else if (
            MyStriCmp (TokenList[0], L"pass_uga_through") ||
            MyStriCmp (TokenList[0], L"uga_pass_through")
        ) {
            #if REFIT_DEBUG > 0
            if (!OuterLoop) {
                UpdatedToken = LogUpdate (
                    TokenList[0], NotRunBefore, TRUE
                );
            }
            #endif

            // DA_TAG: Accomodate Deprecation
            GlobalConfig.PassUgaThrough = HandleBoolean (
                TokenList, TokenCount
            );
        }
        else if (
            MyStriCmp (TokenList[0], L"disable_reload_gop") ||
            MyStriCmp (TokenList[0], L"decline_reload_gop") ||
            MyStriCmp (TokenList[0], L"decline_reloadgop" )
        ) {
            #if REFIT_DEBUG > 0
            if (!OuterLoop) {
                UpdatedToken = LogUpdate (
                    TokenList[0], NotRunBefore, TRUE
                );
            }
            #endif

            // DA_TAG: Accomodate Deprecation
            DeclineSetting = HandleBoolean (TokenList, TokenCount);
            GlobalConfig.ReloadGOP = (DeclineSetting) ? FALSE : TRUE;
        }
        else if (
            MyStriCmp (TokenList[0], L"disable_apfs_load") ||
            MyStriCmp (TokenList[0], L"decline_apfs_load") ||
            MyStriCmp (TokenList[0], L"decline_apfsload" )
        ) {
            #if REFIT_DEBUG > 0
            if (!OuterLoop) {
                UpdatedToken = LogUpdate (
                    TokenList[0], NotRunBefore, TRUE
                );
            }
            #endif

            // DA_TAG: Accomodate Deprecation
            DeclineSetting = HandleBoolean (TokenList, TokenCount);
            GlobalConfig.SupplyAPFS = (DeclineSetting) ? FALSE : TRUE;
        }
        else if (
            MyStriCmp (TokenList[0], L"disable_apfs_sync") ||
            MyStriCmp (TokenList[0], L"decline_apfs_sync") ||
            MyStriCmp (TokenList[0], L"decline_apfssync" )
        ) {
            #if REFIT_DEBUG > 0
            if (!OuterLoop) {
                UpdatedToken = LogUpdate (
                    TokenList[0], NotRunBefore, TRUE
                );
            }
            #endif

            // DA_TAG: Accomodate Deprecation
            DeclineSetting = HandleBoolean (TokenList, TokenCount);
            GlobalConfig.SyncAPFS = (DeclineSetting) ? FALSE : TRUE;
        }
        else if (
            MyStriCmp (TokenList[0], L"disable_set_applefb") ||
            MyStriCmp (TokenList[0], L"disable_provide_fb" ) ||
            MyStriCmp (TokenList[0], L"decline_apple_fb"   ) ||
            MyStriCmp (TokenList[0], L"decline_applefb"    )
        ) {
            #if REFIT_DEBUG > 0
            if (!OuterLoop) {
                UpdatedToken = LogUpdate (
                    TokenList[0], NotRunBefore,
                    (AppleFirmware) ? TRUE : FALSE
                );
            }
            #endif

            // DA_TAG: Skip on UEFI-PC ... Default Always Used
            if (AppleFirmware) {
                // DA_TAG: Accomodate Deprecation
                DeclineSetting = HandleBoolean (TokenList, TokenCount);
                GlobalConfig.SetAppleFB = (DeclineSetting) ? FALSE : TRUE;
            }
        }
        else if (
            MyStriCmp (TokenList[0], L"decline_help_icon")
        ) {
            #if REFIT_DEBUG > 0
            if (!OuterLoop) {
                UpdatedToken = LogUpdate (
                    TokenList[0], NotRunBefore, TRUE
                );
            }
            #endif

            DeclineSetting = HandleBoolean (TokenList, TokenCount);
            GlobalConfig.HelpIcon = (DeclineSetting) ? FALSE : TRUE;
        }
        else if (
            MyStriCmp (TokenList[0], L"decline_help_text") ||
            MyStriCmp (TokenList[0], L"decline_text_help") ||
            MyStriCmp (TokenList[0], L"decline_texthelp" )
        ) {
            #if REFIT_DEBUG > 0
            if (!OuterLoop) {
                UpdatedToken = LogUpdate (
                    TokenList[0], NotRunBefore, TRUE
                );
            }
            #endif

            // DA_TAG: Accomodate Deprecation
            DeclineSetting = HandleBoolean (TokenList, TokenCount);
            GlobalConfig.HelpText = (DeclineSetting) ? FALSE : TRUE;
        }
        else if (
            MyStriCmp (TokenList[0], L"decline_help_size")
        ) {
            #if REFIT_DEBUG > 0
            if (!OuterLoop) {
                UpdatedToken = LogUpdate (
                    TokenList[0], NotRunBefore, TRUE
                );
            }
            #endif

            DeclineSetting = HandleBoolean (TokenList, TokenCount);
            GlobalConfig.HelpSize = (DeclineSetting) ? FALSE : TRUE;
        }
        else if (
            MyStriCmp (TokenList[0], L"disable_legacy_sync")
        ) {
            #if REFIT_DEBUG > 0
            if (!OuterLoop) {
                UpdatedToken = LogUpdate (
                    TokenList[0], NotRunBefore, TRUE
                );
            }
            #endif

            DeclineSetting = HandleBoolean (TokenList, TokenCount);
            GlobalConfig.LegacySync = (DeclineSetting) ? FALSE : TRUE;
        }
        else if (
            MyStriCmp (TokenList[0], L"follow_symlinks")
        ) {
            #if REFIT_DEBUG > 0
            if (!OuterLoop) {
                UpdatedToken = LogUpdate (
                    TokenList[0], NotRunBefore, TRUE
                );
            }
            #endif

            MY_FREE_POOL(GlobalConfig.FollowSymlinks);
            if (TokenCount == 1) {
                // Token set alone
                GlobalConfig.FollowSymlinks = StrDuplicate (
                    SYM_TAG_ALL
                );
            }
            else {
                // Token set with parameters
                if (!MyStriCmp (TokenList[1], L"false") &&
                    !MyStriCmp (TokenList[1], L"off")   &&
                    !MyStriCmp (TokenList[1], L"0")
                ) {
                    GlobalConfig.FollowSymlinks = StrDuplicate (
                        (TokenCount == 2) ? SYM_TAG_ALL : TokenList[2]
                    );
                }
                else {
                    GlobalConfig.FollowSymlinks = (TokenCount == 2)
                        ? StrDuplicate (SYM_TAG_OFF)
                        : PoolPrint (
                            L"%s,%s", SYM_TAG_OFF, TokenList[2]
                        );
                }
            }
        }
        else if (
            MyStriCmp (TokenList[0], L"csr_normalise") ||
            MyStriCmp (TokenList[0], L"normalise_csr")
        ) {
            #if REFIT_DEBUG > 0
            if (!OuterLoop) {
                UpdatedToken = LogUpdate (
                    TokenList[0], NotRunBefore, TRUE
                );
            }
            #endif

            // DA_TAG: Accomodate Deprecation
            GlobalConfig.NormaliseCSR = HandleBoolean (
                TokenList, TokenCount
            );
        }
        else if (
            MyStriCmp (TokenList[0], L"csr_dynamic") ||
            MyStriCmp (TokenList[0], L"active_csr" )
        ) {
            #if REFIT_DEBUG > 0
            if (!OuterLoop) {
                UpdatedToken = LogUpdate (
                    TokenList[0], NotRunBefore, TRUE
                );
            }
            #endif

            // DA_TAG: Accomodate Deprecation
            // DA-TAG: Signed integer as can have negative value
            HandleSignedInt (
                TokenList, TokenCount,
                &(GlobalConfig.DynamicCSR)
            );
        }
        else if (
            MyStriCmp (TokenList[0], L"disable_nvram_paniclog")
        ) {
            #if REFIT_DEBUG > 0
            if (!OuterLoop) {
                UpdatedToken = LogUpdate (
                    TokenList[0], NotRunBefore, TRUE
                );
            }
            #endif

            GlobalConfig.DisableNvramPanicLog = HandleBoolean (
                TokenList, TokenCount
            );
        }
        else if (
            MyStriCmp (TokenList[0], L"disable_check_compat") ||
            MyStriCmp (TokenList[0], L"disable_compat_check")
        ) {
            #if REFIT_DEBUG > 0
            if (!OuterLoop) {
                UpdatedToken = LogUpdate (
                    TokenList[0], NotRunBefore, TRUE
                );
            }
            #endif

            GlobalConfig.DisableCheckCompat = HandleBoolean (
                TokenList, TokenCount
            );
        }
        else if (
            MyStriCmp (TokenList[0], L"disable_check_amfi") ||
            MyStriCmp (TokenList[0], L"disable_amfi")
        ) {
            #if REFIT_DEBUG > 0
            if (!OuterLoop) {
                UpdatedToken = LogUpdate (
                    TokenList[0], NotRunBefore, TRUE
                );
            }
            #endif

            GlobalConfig.DisableCheckAMFI = HandleBoolean (
                TokenList, TokenCount
            );
        }
        else if (
            !GotNoneNoBootLogo &&
            (
                MyStriCmp (TokenList[0], L"disable_exitlogo_image") ||
                MyStriCmp (TokenList[0], L"disable_bootlogo_image") ||
                MyStriCmp (TokenList[0], L"disable_bootlogo")
            )
        ) {
            #if REFIT_DEBUG > 0
            if (!OuterLoop && !OutLoopNoBootLogo) {
                UpdatedToken = LogUpdate (
                    TokenList[0], NotRunBefore, TRUE
                );
            }
            #endif

            GotNoBootLogoAll = FALSE;
            if (!OuterLoop && !OutLoopNoBootLogo) {
                // DA-TAG: Allows reset/override in 'included' config files
                OutLoopNoBootLogo            = TRUE;
                GlobalConfig.DisableBootLogo = DISABLE_BOOTLOGO_OFF;
            }

            for (i = 1; i < TokenCount; i++) {
                Flag = TokenList[i];
                if (MyStrBegins (L"Off", Flag)) {
                    // DA-TAG: Required despite earlier reset
                    //         This will always be used if in token list
                    GotNoneNoBootLogo            = TRUE;
                    GlobalConfig.DisableBootLogo = DISABLE_BOOTLOGO_OFF;
                    break;
                }

                if (!GotNoBootLogoAll) {
                    // DA-TAG: Arranged as so to prioritise 'Off' above
                    if (MyStrBegins (L"All", Flag)) {
                        GotNoBootLogoAll             = TRUE;
                        GlobalConfig.DisableBootLogo = DISABLE_BOOTLOGO_ALL;
                    }
                    else {
                        if (0);
                        else if (MyStrBegins (L"Lin", Flag)) GlobalConfig.DisableBootLogo |= DISABLE_BOOTLOGO_LIN;
                        else if (MyStrBegins (L"Win", Flag)) GlobalConfig.DisableBootLogo |= DISABLE_BOOTLOGO_WIN;
                        else BadFlag (Flag, TokenList[0], NotRunBefore);
                    }
                }
            } // for
        }
        else if (
            MyStriCmp (TokenList[0], L"disable_exitlogo_scale") ||
            MyStriCmp (TokenList[0], L"disable_bootlogo_scale")
        ) {
            #if REFIT_DEBUG > 0
            if (!OuterLoop) {
                UpdatedToken = LogUpdate (
                    TokenList[0], NotRunBefore, TRUE
                );
            }
            #endif

            DeclineSetting = HandleBoolean (TokenList, TokenCount);
            GlobalConfig.BootLogoScale = (DeclineSetting) ? FALSE : TRUE;
        }
        else if (
            MyStriCmp (TokenList[0], L"disable_exitlogo_clear") ||
            MyStriCmp (TokenList[0], L"disable_bootlogo_clear")
        ) {
            #if REFIT_DEBUG > 0
            if (!OuterLoop) {
                UpdatedToken = LogUpdate (
                    TokenList[0], NotRunBefore, TRUE
                );
            }
            #endif

            DeclineSetting = HandleBoolean (TokenList, TokenCount);
            GlobalConfig.BootLogoClear = (DeclineSetting) ? FALSE : TRUE;
        }
        else if (
            MyStriCmp (TokenList[0], L"supply_nvme")
        ) {
            #if REFIT_DEBUG > 0
            if (!OuterLoop) {
                UpdatedToken = LogUpdate (
                    TokenList[0], NotRunBefore, TRUE
                );
            }
            #endif

            GlobalConfig.SupplyNVME = HandleBoolean (
                TokenList, TokenCount
            );
        }
        else if (
            MyStriCmp (TokenList[0], L"supply_uefi")
        ) {
            #if REFIT_DEBUG > 0
            if (!OuterLoop) {
                UpdatedToken = LogUpdate (
                    TokenList[0], NotRunBefore, TRUE
                );
            }
            #endif

            GlobalConfig.SupplyUEFI = HandleBoolean (
                TokenList, TokenCount
            );
        }
        else if (
            IsStriStr (TokenList[0], L"esp_filter") ||
            IsStriStr (TokenList[0], L"espfilter")
        ) {
            #if REFIT_DEBUG > 0
            if (!OuterLoop) {
                UpdatedToken = LogUpdate (
                    TokenList[0], NotRunBefore, TRUE
                );
            }
            #endif

            DeclineSetting = HandleBoolean (TokenList, TokenCount);
            if (MyStriCmp (TokenList[0], L"enable_esp_filter")) {
                GlobalConfig.ScanAllESP = (DeclineSetting) ? FALSE : TRUE;
            }
            else {
                if (MyStriCmp (TokenList[0], L"disable_esp_filter") ||
                    MyStriCmp (TokenList[0], L"disable_espfilter" )
                ) {
                    // DA_TAG: Duplication Purely to Accomodate Deprecation
                    //         Change top level 'substring' check when dropped
                    GlobalConfig.ScanAllESP = DeclineSetting;
                }
            }
        }
        else if (
            MyStriCmp (TokenList[0], L"scale_ui")
        ) {
            #if REFIT_DEBUG > 0
            if (!OuterLoop) {
                UpdatedToken = LogUpdate (
                    TokenList[0], NotRunBefore, TRUE
                );
            }
            #endif

            // DA-TAG: Signed integer as can have negative value
            HandleSignedInt (
                TokenList, TokenCount,
                &(GlobalConfig.ScaleUI)
            );
        }
        else if (
            MyStriCmp (TokenList[0], L"disable_nvram_protect") ||
            MyStriCmp (TokenList[0], L"decline_nvram_protect") ||
            MyStriCmp (TokenList[0], L"decline_nvramprotect" )
        ) {
            #if REFIT_DEBUG > 0
            if (!OuterLoop) {
                UpdatedToken = LogUpdate (
                    TokenList[0], NotRunBefore,
                    (AppleFirmware) ? TRUE : FALSE
                );
            }
            #endif

            // DA_TAG: Skip on UEFI-PC ... Default Always Used
            if (AppleFirmware) {
                // DA_TAG: Accomodate Deprecation
                DeclineSetting = HandleBoolean (TokenList, TokenCount);
                GlobalConfig.NvramProtect = (DeclineSetting) ? FALSE : TRUE;
            }
        }
        else if (
            MyStriCmp (TokenList[0], L"disable_pass_gop_thru")
        ) {
            #if REFIT_DEBUG > 0
            if (!OuterLoop) {
                UpdatedToken = LogUpdate (
                    TokenList[0], NotRunBefore, TRUE
                );
            }
            #endif

            DeclineSetting = HandleBoolean (TokenList, TokenCount);
            GlobalConfig.PassGopThrough = (DeclineSetting) ? FALSE : TRUE;
        }
        else if (
            MyStriCmp (TokenList[0], L"renderer_direct_gop") ||
            MyStriCmp (TokenList[0], L"direct_gop_renderer")
        ) {
            #if REFIT_DEBUG > 0
            if (!OuterLoop) {
                UpdatedToken = LogUpdate (
                    TokenList[0], NotRunBefore, TRUE
                );
            }
            #endif

            // DA_TAG: Accomodate Deprecation
            GlobalConfig.DirectGOP = HandleBoolean (
                TokenList, TokenCount
            );
        }
        else if (
            MyStriCmp (TokenList[0], L"force_trim") ||
            MyStriCmp (TokenList[0], L"trim_force")
        ) {
            #if REFIT_DEBUG > 0
            if (!OuterLoop) {
                UpdatedToken = LogUpdate (
                    TokenList[0], NotRunBefore, TRUE
                );
            }
            #endif

            // DA_TAG: Accomodate Deprecation
            GlobalConfig.ForceTRIM = HandleBoolean (
                TokenList, TokenCount
            );
        }
        else if (
            TokenCount == 2 &&
            MyStriCmp (TokenList[0], L"mouse_size")
        ) {
            #if REFIT_DEBUG > 0
            if (!OuterLoop) {
                UpdatedToken = LogUpdate (
                    TokenList[0], NotRunBefore, TRUE
                );
            }
            #endif

            HandleUnsignedInt (
                TokenList, TokenCount, &i
            );
            if (i >= DEFAULT_MOUSE_SIZE) {
                GlobalConfig.IconSizes[ICON_SIZE_MOUSE] = i;
            }
        }
        else if (
            TokenCount == 2 &&
            MyStriCmp (TokenList[0], L"mouse_speed")
        ) {
            #if REFIT_DEBUG > 0
            if (!OuterLoop) {
                UpdatedToken = LogUpdate (
                    TokenList[0], NotRunBefore, TRUE
                );
            }
            #endif

            HandleUnsignedInt (
                TokenList, TokenCount, &i
            );

            if (0);
            else if (i <  1)      i =  1;
            else if (i > 32)      i = 32;
            GlobalConfig.MouseSpeed =  i;
        }
        else if (
            MyStriCmp (TokenList[0], L"continue_on_warning")
        ) {
            #if REFIT_DEBUG > 0
            if (!OuterLoop) {
                UpdatedToken = LogUpdate (
                    TokenList[0], NotRunBefore, TRUE
                );
            }
            #endif

            GlobalConfig.ContinueOnWarning = HandleBoolean (
                TokenList, TokenCount
            );
        }
        else if (
            MyStriCmp (TokenList[0], L"decouple_key_f10")
        ) {
            #if REFIT_DEBUG > 0
            if (!OuterLoop) {
                UpdatedToken = LogUpdate (
                    TokenList[0], NotRunBefore, TRUE
                );
            }
            #endif

            GlobalConfig.DecoupleKeyF10 = HandleBoolean (
                TokenList, TokenCount
            );
        }
        else if (
            TokenCount == 2 &&
            (
                MyStriCmp (TokenList[0], L"row_icons_move") ||
                MyStriCmp (TokenList[0], L"icon_row_move")
            )
        ) {
            #if REFIT_DEBUG > 0
            if (!OuterLoop) {
                UpdatedToken = LogUpdate (
                    TokenList[0], NotRunBefore, TRUE
                );
            }
            #endif

            // DA-TAG: Signed integer as *MAY* have negative value input
            HandleSignedInt (
                TokenList, TokenCount,
                &(GlobalConfig.RowIconsMove)
            );
        }
        else if (
            TokenCount == 2 &&
            (
                MyStriCmp (TokenList[0], L"row_icons_tune") ||
                MyStriCmp (TokenList[0], L"icon_row_tune")
            )
        ) {
            #if REFIT_DEBUG > 0
            if (!OuterLoop) {
                UpdatedToken = LogUpdate (
                    TokenList[0], NotRunBefore, TRUE
                );
            }
            #endif

            HandleTuneInput (
                TokenList[1], &(GlobalConfig.RowIconsTune)
            );
        }
        else if (
            TokenCount == 2 &&
            MyStriCmp (TokenList[0], L"row_tools_tune")
        ) {
            #if REFIT_DEBUG > 0
            if (!OuterLoop) {
                UpdatedToken = LogUpdate (
                    TokenList[0], NotRunBefore, TRUE
                );
            }
            #endif

            HandleTuneInput (
                TokenList[1], &(GlobalConfig.RowToolsTune)
            );
            if (GlobalConfig.RowToolsTune < 1) {
                // Positive value gets...
                // negative value back.
                // Clamp to Value Zero.
                GlobalConfig.RowToolsTune = 0;
            }
        }
        else if (
            TokenCount == 2 &&
            MyStriCmp (TokenList[0], L"scan_delay")
        ) {
            #if REFIT_DEBUG > 0
            if (!OuterLoop) {
                UpdatedToken = LogUpdate (
                    TokenList[0], NotRunBefore, TRUE
                );
            }
            #endif

            HandleUnsignedInt (
                TokenList, TokenCount,
                &(GlobalConfig.ScanDelay)
            );
        }
        else if (
            MyStriCmp (TokenList[0], L"uefi_deep_legacy_scan")
        ) {
            #if REFIT_DEBUG > 0
            if (!OuterLoop) {
                UpdatedToken = LogUpdate (
                    TokenList[0], NotRunBefore, TRUE
                );
            }
            #endif

            GlobalConfig.DeepLegacyScan = HandleBoolean (
                TokenList, TokenCount
            );
        }
        else if (
            MyStriCmp (TokenList[0], L"ransom_drives")
        ) {
            #if REFIT_DEBUG > 0
            if (!OuterLoop) {
                UpdatedToken = LogUpdate (
                    TokenList[0], NotRunBefore,
                    (!AppleFirmware) ? TRUE : FALSE
                );
            }
            #endif

            // DA_TAG: Skip on Apple Mac ... Default Always Used
            if (!AppleFirmware) {
                GlobalConfig.RansomDrives = HandleBoolean (
                    TokenList, TokenCount
                );
            }
        }
        else if (
            MyStriCmp (TokenList[0], L"prefer_uga")
        ) {
            #if REFIT_DEBUG > 0
            if (!OuterLoop) {
                UpdatedToken = LogUpdate (
                    TokenList[0], NotRunBefore, TRUE
                );
            }
            #endif

            GlobalConfig.PreferUGA = HandleBoolean (
                TokenList, TokenCount
            );
        }
        else if (
            MyStriCmp (TokenList[0], L"windows_recovery_files")
        ) {
            #if REFIT_DEBUG > 0
            if (!OuterLoop) {
                UpdatedToken = LogUpdate (
                    TokenList[0], NotRunBefore, TRUE
                );
            }
            #endif

            HandleStrings (
                TokenList, TokenCount,
                &(GlobalConfig.WindowsRecoveryFiles)
            );
        }
        else if (
            MyStriCmp (TokenList[0], L"shutdown_after_timeout")
        ) {
            #if REFIT_DEBUG > 0
            if (!OuterLoop) {
                UpdatedToken = LogUpdate (
                    TokenList[0], NotRunBefore, TRUE
                );
            }
            #endif

            GlobalConfig.ShutdownAfterTimeout = HandleBoolean (
                TokenList, TokenCount
            );
        }
        else if (
            MyStriCmp (TokenList[0], L"set_boot_args")
        ) {
            #if REFIT_DEBUG > 0
            if (!OuterLoop) {
                UpdatedToken = LogUpdate (
                    TokenList[0], NotRunBefore, TRUE
                );
            }
            #endif

            HandleString (
                TokenList, TokenCount,
                &(GlobalConfig.SetBootArgs)
            );

            if (MyStriCmp (GlobalConfig.SetBootArgs, L"-none")) {
                MY_FREE_POOL(GlobalConfig.SetBootArgs);
            }
        }
        else if (
            MyStriCmp (TokenList[0], L"nvram_protect_ex")
        ) {
            #if REFIT_DEBUG > 0
            if (!OuterLoop) {
                UpdatedToken = LogUpdate (
                    TokenList[0], NotRunBefore,
                    (AppleFirmware) ? TRUE : FALSE
                );
            }
            #endif

            // DA_TAG: Skip on UEFI-PC ... Default Always Used
            if (AppleFirmware) {
                GlobalConfig.NvramProtectEx = HandleBoolean (
                    TokenList, TokenCount
                );
            }
        }
        else if (
            MyStriCmp (TokenList[0], L"write_systemd_vars")
        ) {
            #if REFIT_DEBUG > 0
            if (!OuterLoop) {
                UpdatedToken = LogUpdate (
                    TokenList[0], NotRunBefore, TRUE
                );
            }
            #endif

            GlobalConfig.WriteSystemdVars = HandleBoolean (
                TokenList, TokenCount
            );
        }
        else if (
            MyStriCmp (TokenList[0], L"extra_kernel_version_strings")
        ) {
            #if REFIT_DEBUG > 0
            if (!OuterLoop) {
                UpdatedToken = LogUpdate (
                    TokenList[0], NotRunBefore, TRUE
                );
            }
            #endif

            HandleStrings (
                TokenList, TokenCount,
                &(GlobalConfig.ExtraKernelVersionStrings)
            );
        }
        else if (
            MyStriCmp (TokenList[0], L"badram_tag_list") ||
            MyStriCmp (TokenList[0], L"badram_fix_list")
        ) {
            #if REFIT_DEBUG > 0
            if (!OuterLoop) {
                UpdatedToken = LogUpdate (
                    TokenList[0], NotRunBefore, TRUE
                );
            }
            #endif

            HandleStrings (
                TokenList, TokenCount,
                &(GlobalConfig.BadRamTagList)
            );
        }
        else if (
            MyStriCmp (TokenList[0], L"badram_tag_mode") ||
            MyStriCmp (TokenList[0], L"badram_tag_type") ||
            MyStriCmp (TokenList[0], L"badram_fix_type")
        ) {
            #if REFIT_DEBUG > 0
            if (!OuterLoop) {
                UpdatedToken = LogUpdate (
                    TokenList[0], NotRunBefore, TRUE
                );
            }
            #endif

            HandleSignedInt (
                TokenList, TokenCount,
                &(GlobalConfig.BadRamTagType)
            );
        }
        else if (
            MyStriCmp (TokenList[0], L"badram_tag_qwik") ||
            MyStriCmp (TokenList[0], L"badram_tag_wide") ||
            MyStriCmp (TokenList[0], L"badram_fix_wide")
        ) {
            #if REFIT_DEBUG > 0
            if (!OuterLoop) {
                UpdatedToken = LogUpdate (
                    TokenList[0], NotRunBefore, TRUE
                );
            }
            #endif

            GlobalConfig.BadRamTagQwik = HandleBoolean (
                TokenList, TokenCount
            );
        }
        else if (
            TokenCount == 2 &&
            MyStriCmp (TokenList[0], L"max_snapshots")
        ) {
            #if REFIT_DEBUG > 0
            if (!OuterLoop) {
                UpdatedToken = LogUpdate (
                    TokenList[0], NotRunBefore, TRUE
                );
            }
            #endif

            HandleSignedInt (
                TokenList, TokenCount,
                &InputSnapshots
            );

            if (InputSnapshots < MIN_SNAPSHOTS) InputSnapshots = MIN_SNAPSHOTS;
            if (InputSnapshots > MAX_SNAPSHOTS) InputSnapshots = MAX_SNAPSHOTS;
            GlobalConfig.MaxSnapshots = InputSnapshots;
        }
        else if (
            TokenCount == 2 &&
            MyStriCmp (TokenList[0], L"max_tags")
        ) {
            #if REFIT_DEBUG > 0
            if (!OuterLoop) {
                UpdatedToken = LogUpdate (
                    TokenList[0], NotRunBefore, TRUE
                );
            }
            #endif

            HandleUnsignedInt (
                TokenList, TokenCount,
                &(GlobalConfig.MaxTags)
            );
        }
        else if (
            MyStriCmp (TokenList[0], L"enable_and_lock_vmx")
        ) {
            #if REFIT_DEBUG > 0
            if (!OuterLoop) {
                UpdatedToken = LogUpdate (
                    TokenList[0], NotRunBefore, TRUE
                );
            }
            #endif

            GlobalConfig.EnableAndLockVMX = HandleBoolean (
                TokenList, TokenCount
            );
        }
        else if (
            MyStriCmp (TokenList[0], L"spoof_osx_version")
        ) {
            #if REFIT_DEBUG > 0
            if (!OuterLoop) {
                UpdatedToken = LogUpdate (
                    TokenList[0], NotRunBefore,
                    (AppleFirmware) ? TRUE : FALSE
                );
            }
            #endif

            if (AppleFirmware) {
                HandleString (
                    TokenList, TokenCount,
                    &(GlobalConfig.SpoofOSXVersion)
                );
            }
        }
        else if (
            MyStriCmp (TokenList[0], L"support_gzipped_loaders")
        ) {
            #if REFIT_DEBUG > 0
            if (!OuterLoop) {
                UpdatedToken = LogUpdate (
                    TokenList[0], NotRunBefore, TRUE
                );
            }
            #endif

            GlobalConfig.GzippedLoaders = HandleBoolean (
                TokenList, TokenCount
            );
        }
        else if (
            TokenCount == 2 &&
            MyStriCmp (TokenList[0], L"nvram_variable_limit")
        ) {
            #if REFIT_DEBUG > 0
            if (!OuterLoop) {
                UpdatedToken = LogUpdate (
                    TokenList[0], NotRunBefore, TRUE
                );
            }
            #endif

            HandleUnsignedInt (
                TokenList, TokenCount,
                &(GlobalConfig.NvramVariableLimit)
            );
        }
        else if (
            MyStriCmp (TokenList[0], L"unicode_collation")
        ) {
            #if REFIT_DEBUG > 0
            if (!OuterLoop) {
                UpdatedToken = LogUpdate (
                    TokenList[0], NotRunBefore, TRUE
                );
            }
            #endif

            GlobalConfig.UnicodeCollation = HandleBoolean (
                TokenList, TokenCount
            );
        }
        else if (
            CheckManual    &&
            !DoneManual    &&
            TokenCount > 1 &&
            MyStriCmp (TokenList[0], L"menuentry")
        ) {
            // DA-TAG: Do not log this or set 'UpdatedToken'
            DoneManual = TRUE;
        }
        else {
            if (OuterLoop                             &&
                TokenCount == 2                       &&
                !MyStriCmp (TokenList[1], FileName)   &&
                 MyStriCmp (TokenList[0], L"include") &&
                 MyStriCmp (FileName, GlobalConfig.ConfigFilename)
            ) {
                #if REFIT_DEBUG > 0
                // DA-TAG: Always log this in case LogLevel is overriden
                RealLogLevel = 0;
                HighLogLevel = MaxLogLevel * 10;
                if (GlobalConfig.LogLevel < LOGLEVELMIN) {
                    RealLogLevel = GlobalConfig.LogLevel;
                    GlobalConfig.LogLevel = HighLogLevel;
                }

                if (NotRunBefore) MuteLogger = FALSE;
                if (FirstInclude) {
                    LOG_MSG("\n");
                    LOG_MSG("Detected Override File(s) - L O A D   C O N F I G   O V E R R I D E S");
                }
                LOG_MSG(
                    "%s%s* Supplementary Configuration ... %s",
                    (FirstInclude) ? L"" : L"\n",
                    OffsetNext,
                    TokenList[1]
                );
                FirstInclude = FALSE;
                LOG_MSG("%s*** Examine Included File ***", OffsetNext);
                if (NotRunBefore) MuteLogger = TRUE; /* Explicit For FB Infer */
                #endif

                // Set 'OuterLoop' to 'false' to break any 'include' chains
                OuterLoop = FALSE;
                ReadConfig (TokenList[1]);
                OuterLoop = TRUE;
                // Reset 'OuterLoop' to accomodate multiple instances in main file

                #if REFIT_DEBUG > 0
                if (NotRunBefore) MuteLogger = TRUE; /* Explicit For FB Infer */

                // DA-TAG: Restore the RealLogLevel
                if (GlobalConfig.LogLevel == HighLogLevel) {
                    GlobalConfig.LogLevel  = RealLogLevel;
                }
                #endif
            }
        }

        FreeTokenLine (&TokenList, &TokenCount);
    } // while {Infinite}

    MY_FREE_FILE(File);

    if (OuterLoop) {
        ExitOuter (
            #if REFIT_DEBUG > 0
            ValidInclude, NotRunBefore
            #endif
        );
        ReadLoops = 0;

        #if REFIT_DEBUG > 0
        // Reset Misc Flags
        RESET_MISC(FALSE, TRUE, TRUE);
        #endif
    }
    else {
        // Reset Loop Count
        ReadLoops = ReadLoops - 1;

        #if REFIT_DEBUG > 0
        if (NotRunBefore) MuteLogger = FALSE;
        if (!UpdatedToken) {
            if (!DoneManual) {
                LOG_MSG(
                    "%s  - Active Tokens *NOT* Found",
                    OffsetNext
                );
            }
            else {
                LOG_MSG(
                    "%s  - Only Got Manual Stanza(s) ... Handle Later",
                    OffsetNext
                );
            }
        }
        LOG_MSG(
            "%s*** Handled Included File ***",
            OffsetNext
        );
        // DA-TAG: No 'TRUE' Flag
        #endif
    }
} // VOID ReadConfig()

/*
 * Main/config.h
 * General header file
 *
 * Copyright (c) 2006-2009 Christoph Pfisterer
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
 * Modifications for rEFInd Copyright (c) 2012-2020 Roderick W. Smith
 *
 * Modifications distributed under the terms of the GNU General Public
 * License (GPL) version 3 (GPLv3), a copy of which must be distributed
 * with this source code or binaries made from it.
 *
 */
/**
** Modified for RefindPlus
** Copyright (c) 2024 - 2026 Dayo Akanji (sf.net/u/dakanji/profile)
**
** Modifications distributed under the preceding terms.
**/

#ifndef __CONFIG_H_
#define __CONFIG_H_

#ifdef __MAKEWITH_GNUEFI
#include "efi.h"
#else
#include "../include/tiano_includes.h"
#endif
#include "global.h"

typedef struct {
    UINT8   *BufferData;
    UINTN    BufferSize;
    UINTN    Encoding;
    CHAR8   *End08Ptr;
    CHAR8   *Current08Ptr;
    CHAR16  *Current16Ptr;
    CHAR16  *End16Ptr;
} REFIT_FILE;

#define MIN_SNAPSHOTS            (0)
#define MAX_SNAPSHOTS           (99)

#define DONT_SCAN_VOLUMES L"LRS_ESP"
#define ALSO_SCAN_DIRS    L"boot"
#define BTRFS_LOCATIONS   L"@/boot,root/boot,@root/boot"

// Note: Combined with misc 'XYZ_FILES' items to create default
#if defined (EFIX64)
#   define SP_FILES \
L"refind_x64_REL.efi,refind_x64_DBG.efi,refind_x64_NPT.efi,\
x64_RefindPlus_REL.efi,x64_RefindPlus_DBG.efi,x64_RefindPlus_NPT.efi, \
REL-OpenCore.efi,DBG-OpenCore.efi,BOOTx64-REL.efi,BOOTx64-DBG.efi,BOOTx64-NPT.efi"
#elif defined(EFI32)
#   define SP_FILES \
L"refind_ia32_REL.efi,refind_ia32_DBG.efi,refind_ia32_NPT.efi,\
ia32_RefindPlus_REL.efi,ia32_RefindPlus_DBG.efi,ia32_RefindPlus_NPT.efi, \
REL-OpenCore.efi,DBG-OpenCore.efi,BOOTx64-REL.efi,BOOTx64-DBG.efi,BOOTx64-NPT.efi"
#elif defined(EFIAARCH64)
#   define SP_FILES \
L"refind_aa64_REL.efi,refind_aa64_DBG.efi,refind_aa64_NPT.efi,\
aa64_RefindPlus_REL.efi,aa64_RefindPlus_DBG.efi,aa64_RefindPlus_NPT.efi, \
REL-OpenCore.efi,DBG-OpenCore.efi,BOOTx64-REL.efi,BOOTx64-DBG.efi,BOOTx64-NPT.efi"
#else
#   define SP_FILES \
L"refind_REL.efi,refind_DBG.efi,refind_NPT.efi,\
RefindPlus_REL.efi,RefindPlus_DBG.efi,RefindPlus_NPT.efi, \
REL-OpenCore.efi,DBG-OpenCore.efi,BOOTx64-REL.efi,BOOTx64-DBG.efi,BOOTx64-NPT.efi"
#endif

// Note: Combined with misc 'XYZ_FILES' items to create default
#if defined (EFIX64)
#define DONT_SCAN_FILES \
L"shim.efi,shimx64.efi,shim-fedora.efi,shim-centos.efi,PreLoader.efi,fb.efi,fbx64.efi"
#elif defined(EFI32)
#define DONT_SCAN_FILES \
L"shim.efi,shimia32.efi,shim-fedora.efi,shim-centos.efi,PreLoader.efi,fb.efi,fbia32.efi"
#elif defined(EFIAARCH64)
#define DONT_SCAN_FILES \
L"shim.efi,shimaa64.efi,shim-fedora.efi,shim-centos.efi,PreLoader.efi,fb.efi,fbaa64.efi"
#else
#define DONT_SCAN_FILES \
L"shim.efi,shim-fedora.efi,shim-centos.efi,PreLoader.efi,fb.efi"
#endif

VOID ReadConfig (CHAR16 *FileName);
VOID ScanUserConfigured (CHAR16 *FileName);
VOID FreeTokenLine (
    IN OUT CHAR16        ***TokenList,
    IN OUT UINTN           *TokenCount
);

EFI_STATUS RefitReadFile (
    IN     EFI_FILE_HANDLE  BaseDir,
    IN     CHAR16          *FileName,
    IN OUT REFIT_FILE      *File,
    OUT    UINTN           *size
);

UINTN ReadTokenLine (
    IN  REFIT_FILE         *File,
    OUT CHAR16           ***TokenList
);

REFIT_FILE * ReadLinuxOptionsFile (
    IN CHAR16              *LoaderPath,
    IN REFIT_VOLUME        *Volume
);

CHAR16 * GetFirstOptionsFromFile (
    IN CHAR16              *LoaderPath,
    IN REFIT_VOLUME        *Volume
);
CHAR16 * ReadLine (
    IN  REFIT_FILE         *File
);

#endif

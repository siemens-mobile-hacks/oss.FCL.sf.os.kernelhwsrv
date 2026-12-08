// Copyright (c) 2026 the simba project.
// This component and the accompanying materials are made available
// under the terms of the License "Eclipse Public License v1.0"
// which accompanies this distribution, and is available
// at the URL "http://www.eclipse.org/legal/epl-v10.html".
//
// Description:
// e32/compsupp/gcce/ksrt_gcce.cpp
// libsupc++ compares type_info names with strcmp().
//

#include <kernel/kernel.h>

extern "C" int strcmp(const char* aLeft, const char* aRight)
	{
	const TUint8* left = (const TUint8*)aLeft;
	const TUint8* right = (const TUint8*)aRight;
	while (*left && *left == *right)
		{
		++left;
		++right;
		}
	return *left - *right;
	}

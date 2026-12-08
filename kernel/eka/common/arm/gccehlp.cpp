// Copyright (c) 2026 the simba project.
// This component and the accompanying materials are made available
// under the terms of the License "Eclipse Public License v1.0"
// which accompanies this distribution, and is available
// at the URL "http://www.eclipse.org/legal/epl-v10.html".
//
// Description:
// e32\common\arm\gccehlp.cpp
// With gccehlp.cia, the GCCE counterpart of armcchlp.cia: the compiler support functions of the Run-time ABI
// for the ARM Architecture that the frozen kernel ABI exports and that GCC does not supply in exportable form.
//

#include "../common.h"

extern "C" {

// Unaligned memory access
EXPORT_C int __aeabi_uread4(void* aAddress)
	{
	const TUint8* p = (const TUint8*)aAddress;
	return p[0] | (p[1] << 8) | (p[2] << 16) | (p[3] << 24);
	}

EXPORT_C int __aeabi_uwrite4(int aValue, void* aAddress)
	{
	TUint8* p = (TUint8*)aAddress;
	p[0] = (TUint8)aValue;
	p[1] = (TUint8)(aValue >> 8);
	p[2] = (TUint8)(aValue >> 16);
	p[3] = (TUint8)(aValue >> 24);
	return aValue;
	}

EXPORT_C long long __aeabi_uread8(void* aAddress)
	{
	const TUint8* p = (const TUint8*)aAddress;
	return (TUint32)__aeabi_uread4((void*)p) | ((long long)__aeabi_uread4((void*)(p + 4)) << 32);
	}

EXPORT_C long long __aeabi_uwrite8(long long aValue, void* aAddress)
	{
	TUint8* p = (TUint8*)aAddress;
	__aeabi_uwrite4((int)aValue, p);
	__aeabi_uwrite4((int)(aValue >> 32), p + 4);
	return aValue;
	}

// One-time construction of static objects: bit 0 of the guard says the object is constructed.
// The guard does not serialise threads: two threads may run the same construction at the same time.
EXPORT_C int __cxa_guard_acquire(TInt* aGuard)
	{
	return !(*aGuard & 1);
	}

EXPORT_C void __cxa_guard_release(TInt* aGuard)
	{
	*aGuard = 1;
	}

EXPORT_C void __cxa_guard_abort(TInt* /*aGuard*/)
	{
	}

}

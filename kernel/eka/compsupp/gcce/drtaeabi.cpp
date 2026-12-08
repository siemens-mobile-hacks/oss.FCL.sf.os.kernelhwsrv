// Copyright (c) 2026 siepatchdb@c.j.r
// This component and the accompanying materials are made available
// under the terms of the License "Eclipse Public License v1.0"
// which accompanies this distribution, and is available
// at the URL "http://www.eclipse.org/legal/epl-v10.html".
//
// Description:
// e32/compsupp/gcce/drtaeabi.cpp
// The run-time support DLL of GCCE user-side binaries. It holds the one copy of the C++ exception
// handling state and run-time type information that every binary of a process shares: the libsupc++
// functions and objects listed at the end of this file, and, in place of the libsupc++ ones with writable
// static data, the per-thread handlers and the exception object allocation below. GCC-compiled catch
// handlers only accept exceptions that libsupc++ threw, so this takes the place of the RVCT runtime in
// ../symaehabi.
// libgcc builds its unwinder hidden, so each binary links its own copy; the copies share their state
// through the unwind control block and find the index tables of other binaries with
// __gnu_Unwind_Find_exidx below.
//

#include <e32std.h>
#include <e32svr.h>
#include <e32rom.h>
#include <e32def_private.h>
#include <e32panic.h>
#include <unwind.h>

// The per-thread exception handling state of libsupc++ (unwind-cxx.h, ARM EABI unwinder)
struct __cxa_eh_globals
	{
	TAny* iCaughtExceptions;
	TUint iUncaughtExceptions;
	TAny* iPropagatingExceptions;
	};

// The header libsupc++ puts in front of every exception object (__cxa_refcounted_exception of unwind-cxx.h,
// ARM EABI unwinder), which __cxa_allocate_exception below allocates and clears.
struct TCxaRefcountedException
	{
	TInt iReferenceCount;
	const TAny* iExceptionType;
	void (*iExceptionDestructor)(TAny*);
	void (*iUnexpectedHandler)();
	void (*iTerminateHandler)();
	TAny* iNextException;
	TInt iHandlerCount;
	TAny* iNextPropagatingException;
	TInt iPropagationCount;
	_Unwind_Control_Block iUnwindHeader;
	};

// The size of a dependent exception (__cxa_dependent_exception of unwind-cxx.h) is that of the header
const TInt KCxaDependentExceptionSize = sizeof(TCxaRefcountedException) - sizeof(TInt);

// The largest exception object the emergency slot of a thread takes: its header and an XLeaveException
const TInt KEmergencyObjectSize = sizeof(TCxaRefcountedException) + 8;

// CallThrdProcEntry in usrt3_1.lib makes one on the stack of every thread before it runs any user code,
// so the state of a thread and its emergency slot need no heap, as in ../symaehabi/symbian_support.h.
// The RVCT class reserves 168 bytes, aligned to 8.
class TCppRTExceptionsGlobals
	{
public:
	IMPORT_C TCppRTExceptionsGlobals();
	IMPORT_C void Init2ndEmergencyBuffer();
	IMPORT_C void Kill2ndEmergencyBuffer();
public:
	__cxa_eh_globals iGlobals;
	std::terminate_handler iTerminateHandler;
	std::unexpected_handler iUnexpectedHandler;
	TBool iEmergencySlotInUse;
	TUint64 iEmergencySlot[KEmergencyObjectSize / sizeof(TUint64)];
	};

__ASSERT_COMPILE(sizeof(TCppRTExceptionsGlobals) <= 168);

static TCppRTExceptionsGlobals& ThreadGlobals()
	{
	return *static_cast<TCppRTExceptionsGlobals*>(Dll::Tls());
	}

extern "C" EXPORT_C void abort();

EXPORT_C TCppRTExceptionsGlobals::TCppRTExceptionsGlobals()
	{
	iGlobals.iCaughtExceptions = NULL;
	iGlobals.iUncaughtExceptions = 0;
	iGlobals.iPropagatingExceptions = NULL;
	iTerminateHandler = abort;
	iUnexpectedHandler = std::terminate;
	iEmergencySlotInUse = EFalse;
	Dll::SetTls(this);
	}

// The RVCT runtime added a second emergency buffer in the heap; the slot of each thread is the only one here
EXPORT_C void TCppRTExceptionsGlobals::Init2ndEmergencyBuffer()
	{
	}

EXPORT_C void TCppRTExceptionsGlobals::Kill2ndEmergencyBuffer()
	{
	}

// The terminate and unexpected handlers of a thread, which libsupc++ keeps in writable static data
// (eh_terminate.o, eh_unex_handler.o); a DLL that a fixed process links must have none.
namespace std
	{
	EXPORT_C terminate_handler get_terminate() throw()
		{
		return ThreadGlobals().iTerminateHandler;
		}

	EXPORT_C terminate_handler set_terminate(terminate_handler aHandler) throw()
		{
		TCppRTExceptionsGlobals& globals = ThreadGlobals();
		terminate_handler previous = globals.iTerminateHandler;
		globals.iTerminateHandler = aHandler ? aHandler : abort;
		return previous;
		}

	EXPORT_C unexpected_handler get_unexpected() throw()
		{
		return ThreadGlobals().iUnexpectedHandler;
		}

	EXPORT_C unexpected_handler set_unexpected(unexpected_handler aHandler) throw()
		{
		TCppRTExceptionsGlobals& globals = ThreadGlobals();
		unexpected_handler previous = globals.iUnexpectedHandler;
		globals.iUnexpectedHandler = aHandler ? aHandler : terminate;
		return previous;
		}
	}

namespace __cxxabiv1
	{
	EXPORT_C void __terminate(std::terminate_handler aHandler) throw()
		{
		try
			{
			aHandler();
			}
		catch (...)
			{
			}
		abort();
		}

	EXPORT_C void __unexpected(std::unexpected_handler aHandler)
		{
		aHandler();
		std::terminate();
		}
	}

EXPORT_C void std::terminate()
	{
	__cxxabiv1::__terminate(std::get_terminate());
	}

EXPORT_C void std::unexpected()
	{
	__cxxabiv1::__unexpected(std::get_unexpected());
	}

extern "C" {

EXPORT_C __cxa_eh_globals* __cxa_get_globals_fast()
	{
	return &ThreadGlobals().iGlobals;
	}

EXPORT_C __cxa_eh_globals* __cxa_get_globals()
	{
	return __cxa_get_globals_fast();
	}

struct __EIT_entry;

// Find the exception descriptor of the code segment that holds aAddress: the ROM exception search table
// covers ROM images, the kernel knows the RAM-loaded ones (as ../symaehabi/symbian_support.cpp does).
static const TExceptionDescriptor* FindExceptionDescriptor(TLinAddr aAddress)
	{
	const TRomHeader* rom = reinterpret_cast<const TRomHeader*>(UserSvr::RomHeaderAddress());
	const TRomExceptionSearchTable* table =
		reinterpret_cast<const TRomExceptionSearchTable*>(rom->iRomExceptionSearchTable);
	if (table && table->iNumEntries > 0 && aAddress >= table->iEntries[0] &&
		aAddress < table->iEntries[table->iNumEntries])
		{
		TInt low = 0;
		TInt high = table->iNumEntries;
		while (high - low > 1)
			{
			TInt middle = (low + high) / 2;
			if (table->iEntries[middle] > aAddress)
				high = middle;
			else
				low = middle;
			}
		const TRomImageHeader* image = reinterpret_cast<const TRomImageHeader*>(table->iEntries[low]);
		return reinterpret_cast<const TExceptionDescriptor*>(image[-1].iExceptionDescriptor);
		}
	return reinterpret_cast<const TExceptionDescriptor*>(UserSvr::ExceptionDescriptor(aAddress) & ~1u);
	}

// libgcc's unwinder (unwind-arm.c get_eit_entry) asks this for the index table that covers aAddress
EXPORT_C const __EIT_entry* __gnu_Unwind_Find_exidx(TLinAddr aAddress, TInt* aCount)
	{
	const TExceptionDescriptor* descriptor = FindExceptionDescriptor(aAddress);
	if (descriptor == NULL)
		return NULL;
	*aCount = (descriptor->iExIdxLimit - descriptor->iExIdxBase) / 8;
	return reinterpret_cast<const __EIT_entry*>(descriptor->iExIdxBase);
	}

EXPORT_C void abort()
	{
	User::RaiseException(EExcAbort);
	for (;;)
		User::Invariant();
	}

EXPORT_C void __cxa_pure_virtual()
	{
	User::Panic(_L("Pure virtual"), EPureVirtualCalled);
	}

EXPORT_C void __cxa_deleted_virtual()
	{
	User::Panic(_L("Deleted virtual"), EPureVirtualCalled);
	}

// Exception objects come from the heap of the thread; when it is full the emergency slot of the thread
// takes one, so that a thread can still leave with KErrNoMemory. This replaces eh_alloc.o of libsupc++,
// whose emergency pool is writable static data.
EXPORT_C TAny* __cxa_allocate_exception(TUint aThrownSize)
	{
	TInt size = sizeof(TCxaRefcountedException) + aThrownSize;
	TAny* cell = User::Alloc(size);
	if (cell == NULL)
		{
		TCppRTExceptionsGlobals& globals = ThreadGlobals();
		if (globals.iEmergencySlotInUse || size > KEmergencyObjectSize)
			std::terminate();
		globals.iEmergencySlotInUse = ETrue;
		cell = globals.iEmergencySlot;
		}
	Mem::FillZ(cell, sizeof(TCxaRefcountedException));
	return static_cast<TUint8*>(cell) + sizeof(TCxaRefcountedException);
	}

EXPORT_C void __cxa_free_exception(TAny* aThrownObject)
	{
	TAny* cell = static_cast<TUint8*>(aThrownObject) - sizeof(TCxaRefcountedException);
	TCppRTExceptionsGlobals& globals = ThreadGlobals();
	if (cell == globals.iEmergencySlot)
		globals.iEmergencySlotInUse = EFalse;
	else
		User::Free(cell);
	}

EXPORT_C TAny* __cxa_allocate_dependent_exception()
	{
	TAny* exception = User::AllocZ(KCxaDependentExceptionSize);
	if (exception == NULL)
		std::terminate();
	return exception;
	}

EXPORT_C void __cxa_free_dependent_exception(TAny* aException)
	{
	User::Free(aException);
	}

// libsupc++ compares the names of type_info objects with strcmp()
int strcmp(const char* aLeft, const char* aRight)
	{
	const TUint8* left = reinterpret_cast<const TUint8*>(aLeft);
	const TUint8* right = reinterpret_cast<const TUint8*>(aRight);
	while (*left && *left == *right)
		{
		++left;
		++right;
		}
	return *left - *right;
	}

} // extern "C"

// The sized delete of C++14, which the libsupc++ objects call; Symbian's operator delete ignores the size
void operator delete(TAny* aCell, TUint /*aSize*/)
	{
	User::Free(aCell);
	}

// usrt3_1.lib imports the type information of XLeaveException, which RVCT emits with the key function of
// the class. GCC has no key function for it and emits the type information weak in every binary that
// throws or catches it, and elf2e32 exports only global symbols, so this defines it as a global
// __class_type_info; GCC-compiled binaries match their own copies by name.
asm(
	".pushsection .rodata._ZTI15XLeaveException, \"a\"\n"
	".balign 4\n"
	".global _ZTS15XLeaveException\n"
	".type _ZTS15XLeaveException, %object\n"
	".size _ZTS15XLeaveException, 18\n"
	"_ZTS15XLeaveException:\n"
	".asciz \"15XLeaveException\"\n"
	".balign 4\n"
	".global _ZTI15XLeaveException\n"
	".type _ZTI15XLeaveException, %object\n"
	".size _ZTI15XLeaveException, 8\n"
	"_ZTI15XLeaveException:\n"
	".word _ZTVN10__cxxabiv117__class_type_infoE + 8\n"
	".word _ZTS15XLeaveException\n"
	".popsection\n"
	);

// The libsupc++ objects this DLL exports, as RVCT's __rt_exporter_dummy pulls in its own runtime
asm(
	".pushsection .rodata.drtaeabi_exports, \"a\"\n"
	".balign 4\n"
	"drtaeabi_exports:\n"
	".word __cxa_init_primary_exception, __cxa_throw, __cxa_rethrow\n"
	".word __cxa_begin_catch, __cxa_end_catch, __cxa_get_exception_ptr, __cxa_current_exception_type\n"
	".word __cxa_begin_cleanup, __cxa_end_cleanup, __cxa_type_match\n"
	".word __cxa_call_unexpected, __cxa_call_terminate, __cxa_bad_cast, __cxa_bad_typeid\n"
	".word __gxx_personality_v0\n"
	".word _ZSt9terminatev, _ZSt13set_terminatePFvvE, _ZSt13get_terminatev\n"
	".word _ZSt10unexpectedv, _ZSt14set_unexpectedPFvvE, _ZSt14get_unexpectedv\n"
	".word _ZSt18uncaught_exceptionv, _ZSt19uncaught_exceptionsv\n"
	".word __dynamic_cast\n"
	".word _ZTISt9type_info, _ZTIa\n"
	".word _ZTVN10__cxxabiv117__class_type_infoE, _ZTVN10__cxxabiv120__si_class_type_infoE\n"
	".word _ZTVN10__cxxabiv121__vmi_class_type_infoE, _ZTVN10__cxxabiv119__pointer_type_infoE\n"
	".word _ZTVN10__cxxabiv129__pointer_to_member_type_infoE, _ZTVN10__cxxabiv120__function_type_infoE\n"
	".word _ZTVN10__cxxabiv116__enum_type_infoE, _ZTVN10__cxxabiv117__array_type_infoE\n"
	".word _ZTISt9exception, _ZTISt13bad_exception, _ZTISt8bad_cast, _ZTISt10bad_typeid, _ZTISt9bad_alloc\n"
	".word __cxa_vec_new, __cxa_vec_new2, __cxa_vec_new3, __cxa_vec_ctor, __cxa_vec_cctor\n"
	".word __cxa_vec_dtor, __cxa_vec_cleanup, __cxa_vec_delete, __cxa_vec_delete2, __cxa_vec_delete3\n"
	".word __aeabi_vec_ctor_nocookie_nodtor, __aeabi_vec_ctor_cookie_nodtor\n"
	".word __aeabi_vec_cctor_nocookie_nodtor, __aeabi_vec_new_cookie_noctor, __aeabi_vec_new_nocookie\n"
	".word __aeabi_vec_new_cookie_nodtor, __aeabi_vec_new_cookie, __aeabi_vec_dtor, __aeabi_vec_dtor_cookie\n"
	".word __aeabi_vec_delete, __aeabi_vec_delete3, __aeabi_vec_delete3_nodtor\n"
	".word __cxa_guard_acquire, __cxa_guard_release, __cxa_guard_abort\n"
	".popsection\n"
	);

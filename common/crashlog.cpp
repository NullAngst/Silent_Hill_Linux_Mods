#include "crashlog.hpp"

#include <windows.h>
#include <dbghelp.h>

#include <atomic>
#include <cstdint>
#include <string>

#include "log.hpp"

namespace crashlog
{
    namespace
    {
        std::atomic<int> logged{ 0 };
        constexpr int MaxReports = 4;

        bool fatal(DWORD code)
        {
            switch (code)
            {
                case EXCEPTION_ACCESS_VIOLATION:
                case EXCEPTION_ILLEGAL_INSTRUCTION:
                case EXCEPTION_PRIV_INSTRUCTION:
                case EXCEPTION_INT_DIVIDE_BY_ZERO:
                case EXCEPTION_STACK_OVERFLOW:
                case EXCEPTION_ARRAY_BOUNDS_EXCEEDED:
                case EXCEPTION_IN_PAGE_ERROR:
                case STATUS_HEAP_CORRUPTION:
                case STATUS_STACK_BUFFER_OVERRUN:
                    return true;
                default:
                    return false;
            }
        }

        // "Xidi.32.dll+0x1234", or "?" for an address in no module
        std::string where(uintptr_t address)
        {
            HMODULE module = nullptr;
            if (!GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                    reinterpret_cast<LPCSTR>(address), &module) || !module)
                return "?";
            char path[MAX_PATH] = {};
            GetModuleFileNameA(module, path, MAX_PATH);
            std::string name = path;
            const size_t slash = name.find_last_of("\\/");
            if (slash != std::string::npos)
                name.erase(0, slash + 1);
            char offset[32];
            wsprintfA(offset, "+0x%lX", static_cast<unsigned long>(address - reinterpret_cast<uintptr_t>(module)));
            return name + offset;
        }

        bool executable(uintptr_t address)
        {
            MEMORY_BASIC_INFORMATION info;
            if (!VirtualQuery(reinterpret_cast<void*>(address), &info, sizeof(info)) || info.State != MEM_COMMIT)
                return false;
            const DWORD exec = PAGE_EXECUTE | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY;
            return (info.Protect & exec) != 0 && info.Type == MEM_IMAGE;
        }

        LONG CALLBACK handler(EXCEPTION_POINTERS* info)
        {
            const DWORD code = info->ExceptionRecord->ExceptionCode;
            if (!fatal(code) || logged.fetch_add(1) >= MaxReports)
                return EXCEPTION_CONTINUE_SEARCH;

            const auto* c = info->ContextRecord;
            const uintptr_t at = reinterpret_cast<uintptr_t>(info->ExceptionRecord->ExceptionAddress);
            logfile::line("EXCEPTION 0x%08lX at %08lX (%s), thread %lu. If the game closed right after this, this is the crash.",
                static_cast<unsigned long>(code), static_cast<unsigned long>(at), where(at).c_str(), GetCurrentThreadId());
            if (code == EXCEPTION_ACCESS_VIOLATION && info->ExceptionRecord->NumberParameters >= 2)
                logfile::line("  %s address %08lX", info->ExceptionRecord->ExceptionInformation[0] == 0 ? "reading" :
                    info->ExceptionRecord->ExceptionInformation[0] == 1 ? "writing" : "executing",
                    static_cast<unsigned long>(info->ExceptionRecord->ExceptionInformation[1]));
            logfile::line("  eax %08lX ebx %08lX ecx %08lX edx %08lX esi %08lX edi %08lX ebp %08lX esp %08lX",
                c->Eax, c->Ebx, c->Ecx, c->Edx, c->Esi, c->Edi, c->Ebp, c->Esp);

            // Return addresses on the stack: values that point into a module's code
            const NT_TIB* tib = nullptr;
            asm volatile("movl %%fs:0x18, %0" : "=r"(tib));    // this thread's TEB, which starts with the NT_TIB
            uintptr_t sp = c->Esp;
            const uintptr_t top = reinterpret_cast<uintptr_t>(tib->StackBase);
            int shown = 0;
            for (int i = 0; i < 1024 && sp + 4 <= top && shown < 16; ++i, sp += 4)
            {
                const uintptr_t value = *reinterpret_cast<const uint32_t*>(sp);
                if (executable(value))
                {
                    logfile::line("  stack %08lX -> %s", static_cast<unsigned long>(value), where(value).c_str());
                    ++shown;
                }
            }
            return EXCEPTION_CONTINUE_SEARCH;
        }
    }

    namespace
    {
        std::wstring dumpPath;
        LPTOP_LEVEL_EXCEPTION_FILTER previousFilter = nullptr;

        // Called only for a crash nothing else handled, once the game is going down
        LONG WINAPI write_dump(EXCEPTION_POINTERS* info)
        {
            using DumpFn = BOOL(WINAPI*)(HANDLE, DWORD, HANDLE, MINIDUMP_TYPE, PMINIDUMP_EXCEPTION_INFORMATION,
                PMINIDUMP_USER_STREAM_INFORMATION, PMINIDUMP_CALLBACK_INFORMATION);
            static bool written = false;
            if (!written && !dumpPath.empty())
            {
                written = true;
                HMODULE dbghelp = LoadLibraryW(L"dbghelp.dll");
                auto dump = dbghelp ? reinterpret_cast<DumpFn>(reinterpret_cast<void*>(GetProcAddress(dbghelp, "MiniDumpWriteDump"))) : nullptr;
                // One file per crash: <name>_<date>-<time>.dmp
                SYSTEMTIME t;
                GetLocalTime(&t);
                wchar_t stamp[32];
                wsprintfW(stamp, L"_%04u%02u%02u-%02u%02u%02u", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
                std::wstring path = dumpPath;
                const auto dot = path.find_last_of(L'.');
                path.insert(dot == std::wstring::npos ? path.size() : dot, stamp);
                HANDLE file = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
                if (dump && file != INVALID_HANDLE_VALUE)
                {
                    MINIDUMP_EXCEPTION_INFORMATION exception{ GetCurrentThreadId(), info, FALSE };
                    const BOOL ok = dump(GetCurrentProcess(), GetCurrentProcessId(), file, MiniDumpWithIndirectlyReferencedMemory, &exception, nullptr, nullptr);
                    logfile::line("Crash dump %s %ls", ok ? "written to" : "FAILED for", path.c_str());
                }
                if (file != INVALID_HANDLE_VALUE)
                    CloseHandle(file);
            }
            return previousFilter ? previousFilter(info) : EXCEPTION_CONTINUE_SEARCH;
        }
    }

    void install()
    {
        AddVectoredExceptionHandler(0, &handler);
    }

    void enable_dump(const std::wstring& path)
    {
        dumpPath = path;
        previousFilter = SetUnhandledExceptionFilter(&write_dump);
    }
}

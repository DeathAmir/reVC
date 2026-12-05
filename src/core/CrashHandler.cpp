#include "CrashHandler.h"

#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#include <dbghelp.h>
#include <exception>
#include <stdio.h>
#include <wchar.h>

#pragma comment(lib, "Dbghelp.lib")

struct DumpContext
{
    HANDLE file;
    EXCEPTION_POINTERS *exceptionPointers;
    DWORD threadId;
    BOOL success;
    DWORD error;
};

static LONG gCrashHandlerActive;
static PVOID gVectoredHandler;

static BOOL EnsureDirectories(wchar_t *path)
{
    size_t length = wcslen(path);
    for (size_t i = 3; i < length; ++i)
    {
        if (path[i] == L'\\')
        {
            wchar_t saved = path[i];
            path[i] = 0;
            if (!CreateDirectoryW(path, NULL) && GetLastError() != ERROR_ALREADY_EXISTS)
            {
                path[i] = saved;
                return FALSE;
            }
            path[i] = saved;
        }
    }

    if (!CreateDirectoryW(path, NULL) && GetLastError() != ERROR_ALREADY_EXISTS)
        return FALSE;

    return TRUE;
}

static DWORD WINAPI WriteDumpThread(LPVOID parameter)
{
    DumpContext *context = (DumpContext *)parameter;
    MINIDUMP_EXCEPTION_INFORMATION exceptionInfo;
    MINIDUMP_EXCEPTION_INFORMATION *exceptionInfoPointer = NULL;

    if (context->exceptionPointers)
    {
        exceptionInfo.ThreadId = context->threadId;
        exceptionInfo.ExceptionPointers = context->exceptionPointers;
        exceptionInfo.ClientPointers = FALSE;
        exceptionInfoPointer = &exceptionInfo;
    }

    MINIDUMP_TYPE dumpType = (MINIDUMP_TYPE)(
        MiniDumpNormal |
        MiniDumpWithDataSegs |
        MiniDumpWithIndirectlyReferencedMemory |
        MiniDumpWithThreadInfo |
        MiniDumpWithUnloadedModules
    );

    context->success = MiniDumpWriteDump(
        GetCurrentProcess(),
        GetCurrentProcessId(),
        context->file,
        dumpType,
        exceptionInfoPointer,
        NULL,
        NULL
    );

    context->error = context->success ? ERROR_SUCCESS : GetLastError();
    return 0;
}

static BOOL WriteLogFile(const wchar_t *directory, const wchar_t *message)
{
    wchar_t path[MAX_PATH];
    if (wsprintfW(path, L"%s\\reVC_crash.log", directory) <= 0)
        return FALSE;

    HANDLE file = CreateFileW(path, FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE)
        return FALSE;

    int required = WideCharToMultiByte(CP_UTF8, 0, message, -1, NULL, 0, NULL, NULL);
    if (required <= 1)
    {
        CloseHandle(file);
        return FALSE;
    }

    char buffer[4096];
    if (required > (int)sizeof(buffer))
    {
        CloseHandle(file);
        return FALSE;
    }

    WideCharToMultiByte(CP_UTF8, 0, message, -1, buffer, required, NULL, NULL);
    DWORD written = 0;
    BOOL result = WriteFile(file, buffer, (DWORD)(required - 1), &written, NULL) && written == (DWORD)(required - 1);
    CloseHandle(file);
    return result;
}

static void WriteCrashArtifacts(EXCEPTION_POINTERS *exceptionPointers, const wchar_t *reason)
{
    wchar_t directories[3][MAX_PATH];
    wchar_t executablePath[MAX_PATH];
    wchar_t localAppData[MAX_PATH];
    wchar_t temporaryPath[MAX_PATH];
    wchar_t logMessage[4096];
    wchar_t accessDiagnostics[2048];
    wchar_t accessLine[512];
    wchar_t dumpPath[MAX_PATH];
    SYSTEMTIME time;
    DWORD error = ERROR_SUCCESS;
    BOOL dumpWritten = FALSE;
    DWORD count = 0;

    accessDiagnostics[0] = 0;
    GetLocalTime(&time);
    directories[0][0] = 0;
    directories[1][0] = 0;
    directories[2][0] = 0;

    DWORD executableLength = GetModuleFileNameW(NULL, executablePath, MAX_PATH);
    if (executableLength > 0 && executableLength < MAX_PATH)
    {
        wchar_t *separator = wcsrchr(executablePath, L'\\');
        if (separator)
        {
            *separator = 0;
            wsprintfW(directories[count++], L"%s\\CrashDumps", executablePath);
        }
    }

    DWORD localLength = GetEnvironmentVariableW(L"LOCALAPPDATA", localAppData, MAX_PATH);
    if (localLength > 0 && localLength < MAX_PATH)
        wsprintfW(directories[count++], L"%s\\reVC\\CrashDumps", localAppData);

    DWORD tempLength = GetTempPathW(MAX_PATH, temporaryPath);
    if (tempLength > 0 && tempLength < MAX_PATH)
    {
        size_t length = wcslen(temporaryPath);
        if (length > 0 && temporaryPath[length - 1] == L'\\')
            temporaryPath[length - 1] = 0;
        wsprintfW(directories[count++], L"%s\\reVC\\CrashDumps", temporaryPath);
    }

    DWORD exceptionCode = 0;
    ULONG_PTR exceptionAddress = 0;
    if (exceptionPointers && exceptionPointers->ExceptionRecord)
    {
        exceptionCode = exceptionPointers->ExceptionRecord->ExceptionCode;
        exceptionAddress = (ULONG_PTR)exceptionPointers->ExceptionRecord->ExceptionAddress;
    }

    for (DWORD i = 0; i < count; ++i)
    {
        if (!EnsureDirectories(directories[i]))
        {
            error = GetLastError();
            wsprintfW(accessLine, L"Directory access failed: %s (error %lu)\r\n", directories[i], error);
            lstrcatW(accessDiagnostics, accessLine);
            continue;
        }

        wsprintfW(
            dumpPath,
            L"%s\\reVC_%04u%02u%02u_%02u%02u%02u_%lu.dmp",
            directories[i],
            time.wYear,
            time.wMonth,
            time.wDay,
            time.wHour,
            time.wMinute,
            time.wSecond,
            GetCurrentProcessId()
        );

        HANDLE dumpFile = CreateFileW(dumpPath, GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
        if (dumpFile == INVALID_HANDLE_VALUE)
        {
            error = GetLastError();
            wsprintfW(accessLine, L"Dump file access failed: %s (error %lu)\r\n", dumpPath, error);
            lstrcatW(accessDiagnostics, accessLine);
            continue;
        }

        DumpContext context;
        context.file = dumpFile;
        context.exceptionPointers = exceptionPointers;
        context.threadId = GetCurrentThreadId();
        context.success = FALSE;
        context.error = ERROR_SUCCESS;

        HANDLE thread = CreateThread(NULL, 0, WriteDumpThread, &context, 0, NULL);
        if (!thread)
        {
            error = GetLastError();
            wsprintfW(accessLine, L"Dump worker creation failed: %s (error %lu)\\r\\n", dumpPath, error);
            lstrcatW(accessDiagnostics, accessLine);
            CloseHandle(dumpFile);
            DeleteFileW(dumpPath);
            continue;
        }

        WaitForSingleObject(thread, INFINITE);
        CloseHandle(thread);
        CloseHandle(dumpFile);

        if (context.success)
        {
            dumpWritten = TRUE;
            error = ERROR_SUCCESS;
            break;
        }

        error = context.error;
        wsprintfW(accessLine, L"MiniDumpWriteDump failed: %s (error %lu)\\r\\n", dumpPath, error);
        lstrcatW(accessDiagnostics, accessLine);
        DeleteFileW(dumpPath);
    }

    wsprintfW(
        logMessage,
        L"reVC crash report\r\nReason: %s\r\nProcess ID: %lu\r\nThread ID: %lu\r\nException code: 0x%08lX\r\nException address: 0x%p\r\nDump created: %s\r\nDump path: %s\r\nLast error: %lu\r\nAccess diagnostics:\r\n%s\r\nTimestamp: %04u-%02u-%02u %02u:%02u:%02u\r\n\r\n",
        reason ? reason : L"Unhandled exception",
        GetCurrentProcessId(),
        GetCurrentThreadId(),
        exceptionCode,
        (void *)exceptionAddress,
        dumpWritten ? L"yes" : L"no",
        dumpWritten ? dumpPath : L"unavailable",
        error,
        accessDiagnostics,
        time.wYear,
        time.wMonth,
        time.wDay,
        time.wHour,
        time.wMinute,
        time.wSecond
    );

    BOOL logWritten = FALSE;
    for (DWORD i = 0; i < count; ++i)
    {
        if (EnsureDirectories(directories[i]) && WriteLogFile(directories[i], logMessage))
        {
            logWritten = TRUE;
            break;
        }
    }

    if (!logWritten)
        OutputDebugStringW(logMessage);
}


static void WriteStartupLog(BOOL vectoredHandlerInstalled)
{
    wchar_t directories[3][MAX_PATH];
    wchar_t executablePath[MAX_PATH];
    wchar_t localAppData[MAX_PATH];
    wchar_t temporaryPath[MAX_PATH];
    wchar_t path[MAX_PATH];
    wchar_t message[1024];
    DWORD count = 0;
    SYSTEMTIME time;

    directories[0][0] = 0;
    directories[1][0] = 0;
    directories[2][0] = 0;

    DWORD executableLength = GetModuleFileNameW(NULL, executablePath, MAX_PATH);
    if (executableLength > 0 && executableLength < MAX_PATH)
    {
        wchar_t *separator = wcsrchr(executablePath, L'\\');
        if (separator)
        {
            *separator = 0;
            wsprintfW(directories[count++], L"%s\\CrashDumps", executablePath);
        }
    }

    DWORD localLength = GetEnvironmentVariableW(L"LOCALAPPDATA", localAppData, MAX_PATH);
    if (localLength > 0 && localLength < MAX_PATH)
        wsprintfW(directories[count++], L"%s\\reVC\\CrashDumps", localAppData);

    DWORD tempLength = GetTempPathW(MAX_PATH, temporaryPath);
    if (tempLength > 0 && tempLength < MAX_PATH)
    {
        size_t length = wcslen(temporaryPath);
        if (length > 0 && temporaryPath[length - 1] == L'\\')
            temporaryPath[length - 1] = 0;
        wsprintfW(directories[count++], L"%s\\reVC\\CrashDumps", temporaryPath);
    }

    GetLocalTime(&time);
    wsprintfW(
        message,
        L"reVC startup\r\nProcess ID: %lu\r\nVectored handler installed: %s\r\nTimestamp: %04u-%02u-%02u %02u:%02u:%02u\r\n\r\n",
        GetCurrentProcessId(),
        vectoredHandlerInstalled ? L"yes" : L"no",
        time.wYear,
        time.wMonth,
        time.wDay,
        time.wHour,
        time.wMinute,
        time.wSecond
    );

    for (DWORD i = 0; i < count; ++i)
    {
        if (!EnsureDirectories(directories[i]))
            continue;

        if (wsprintfW(path, L"%s\\reVC_startup.log", directories[i]) <= 0)
            continue;

        HANDLE file = CreateFileW(path, FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
        if (file == INVALID_HANDLE_VALUE)
            continue;

        int required = WideCharToMultiByte(CP_UTF8, 0, message, -1, NULL, 0, NULL, NULL);
        if (required > 1 && required < 2048)
        {
            char buffer[2048];
            WideCharToMultiByte(CP_UTF8, 0, message, -1, buffer, required, NULL, NULL);
            DWORD written = 0;
            BOOL result = WriteFile(file, buffer, (DWORD)(required - 1), &written, NULL) && written == (DWORD)(required - 1);
            CloseHandle(file);
            if (result)
                return;
        }
        else
        {
            CloseHandle(file);
        }
    }

    OutputDebugStringW(message);
}

static void ShowCrashDialog(EXCEPTION_POINTERS *exceptionPointers, const wchar_t *reason)
{
    DWORD code = 0;
    void *address = NULL;
    if (exceptionPointers && exceptionPointers->ExceptionRecord)
    {
        code = exceptionPointers->ExceptionRecord->ExceptionCode;
        address = exceptionPointers->ExceptionRecord->ExceptionAddress;
    }

    wchar_t message[2048];
    wsprintfW(
        message,
        L"The game encountered a fatal error and must close.\r\n\r\nReason: %s\r\nException: 0x%08lX\r\nFault address: %p\r\nProcess ID: %lu\r\nThread ID: %lu\r\n\r\nA crash dump and detailed report were saved when possible.\r\nCheck these locations:\r\n1. Game folder\\CrashDumps\\reVC_crash.log\r\n2. %%LOCALAPPDATA%%\\reVC\\CrashDumps\\reVC_crash.log\r\n3. %%TEMP%%\\reVC\\CrashDumps\\reVC_crash.log\r\n\r\nSend the .dmp and reVC_crash.log files for diagnosis.",
        reason ? reason : L"Unhandled exception",
        code,
        address,
        GetCurrentProcessId(),
        GetCurrentThreadId()
    );
    MessageBoxW(NULL, message, L"reVC - Crash Report", MB_OK | MB_ICONERROR | MB_SYSTEMMODAL);
}

static LONG CALLBACK ReVCVectoredExceptionHandler(EXCEPTION_POINTERS *exceptionPointers)
{
    if (!exceptionPointers || !exceptionPointers->ExceptionRecord)
        return EXCEPTION_CONTINUE_SEARCH;

    DWORD exceptionCode = exceptionPointers->ExceptionRecord->ExceptionCode;
    if (exceptionCode == 0xC0000374)
    {
        if (InterlockedCompareExchange(&gCrashHandlerActive, 1, 0) == 0)
        {
            WriteCrashArtifacts(exceptionPointers, L"Vectored heap corruption exception");
            ShowCrashDialog(exceptionPointers, L"Heap corruption (0xC0000374)");
        }
    }

    return EXCEPTION_CONTINUE_SEARCH;
}

static LONG WINAPI ReVCUnhandledExceptionFilter(EXCEPTION_POINTERS *exceptionPointers)
{
    if (InterlockedCompareExchange(&gCrashHandlerActive, 1, 0) == 0)
    {
        WriteCrashArtifacts(exceptionPointers, L"Unhandled Windows exception");
        ShowCrashDialog(exceptionPointers, L"Unhandled Windows exception");
    }

    return EXCEPTION_EXECUTE_HANDLER;
}

static void ReVCTerminateHandler(void)
{
    if (InterlockedCompareExchange(&gCrashHandlerActive, 1, 0) == 0)
        WriteCrashArtifacts(NULL, L"C++ std::terminate");

    TerminateProcess(GetCurrentProcess(), 3);
}

void InstallCrashHandler(void)
{
    gVectoredHandler = AddVectoredExceptionHandler(1, ReVCVectoredExceptionHandler);
    SetUnhandledExceptionFilter(ReVCUnhandledExceptionFilter);
    std::set_terminate(ReVCTerminateHandler);
    WriteStartupLog(gVectoredHandler != NULL);
}

void ReVCLogDiagnostic(const char *category, const char *file, const char *function, int line, const char *details)
{
    wchar_t root[MAX_PATH];
    wchar_t directory[MAX_PATH];
    wchar_t path[MAX_PATH];
    DWORD length = GetEnvironmentVariableW(L"LOCALAPPDATA", root, MAX_PATH);
    if (length == 0 || length >= MAX_PATH)
    {
        length = GetTempPathW(MAX_PATH, root);
        if (length == 0 || length >= MAX_PATH)
        {
            OutputDebugStringA(details ? details : "reVC diagnostic");
            return;
        }
        size_t rootLength = wcslen(root);
        if (rootLength && root[rootLength - 1] == L'\\\\')
            root[rootLength - 1] = 0;
    }

    wsprintfW(directory, L"%s\\\\reVC\\\\CrashDumps", root);
    if (!EnsureDirectories(directory))
    {
        OutputDebugStringA(details ? details : "reVC diagnostic");
        return;
    }
    wsprintfW(path, L"%s\\\\reVC_diagnostics.log", directory);

    HANDLE output = CreateFileW(path, FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (output == INVALID_HANDLE_VALUE)
    {
        OutputDebugStringA(details ? details : "reVC diagnostic");
        return;
    }

    SYSTEMTIME time;
    GetLocalTime(&time);
    char message[2048];
    int count = sprintf_s(
        message,
        sizeof(message),
        "[%04u-%02u-%02u %02u:%02u:%02u] [%s] %s:%d %s: %s\\r\\n",
        time.wYear, time.wMonth, time.wDay, time.wHour, time.wMinute, time.wSecond,
        category ? category : "runtime",
        file ? file : "unknown",
        line,
        function ? function : "unknown",
        details ? details : "no details"
    );
    if (count > 0)
    {
        DWORD written = 0;
        WriteFile(output, message, (DWORD)count, &written, NULL);
    }
    CloseHandle(output);
}
#else
void InstallCrashHandler(void)
{
}

void ReVCLogDiagnostic(const char *, const char *, const char *, int, const char *)
{
}
#endif

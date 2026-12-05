// ---- Run a console program with captured stdout+stderr (P1#20/#22/#5) ------
// CreateProcess does NOT implement shell redirection, so appending
// "> file 2>&1" made the target program receive those tokens as arguments and
// the output file was never created. Output is now redirected through
// inherited handles, and the real exit code is returned.
#pragma once

struct RunCapture {
    bool  launched = false;
    DWORD exitCode = (DWORD)-1;
    std::string text;
};

// cmdLine must be a fully quoted command line WITHOUT any redirection syntax.
static RunCapture runCapture(const std::wstring& cmdLine, DWORD timeoutMs = 30000) {
    RunCapture r;
    wchar_t tf[MAX_PATH];
    GetTempPathW(MAX_PATH, tf);
    GetTempFileNameW(tf, L"cftp", 0, tf);
    std::string outf = wideToUtf8(tf);

    SECURITY_ATTRIBUTES sa{}; sa.nLength = sizeof(sa); sa.bInheritHandle = TRUE;
    HANDLE hOut = CreateFileW(utf8ToWide(outf).c_str(), GENERIC_WRITE, FILE_SHARE_READ,
        &sa, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (hOut == INVALID_HANDLE_VALUE) { DeleteFileW(utf8ToWide(outf).c_str()); return r; }

    STARTUPINFOW si{};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESHOWWINDOW | STARTF_USESTDHANDLES;
    si.wShowWindow = SW_HIDE;
    si.hStdOutput = hOut;
    si.hStdError  = hOut;
    si.hStdInput  = CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ, &sa,
                                OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    PROCESS_INFORMATION pi{};
    std::wstring cmd = cmdLine;   // CreateProcessW may write into the buffer
    BOOL ok = CreateProcessW(nullptr, const_cast<wchar_t*>(cmd.c_str()), nullptr, nullptr,
        TRUE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi);
    if (si.hStdInput != INVALID_HANDLE_VALUE) CloseHandle(si.hStdInput);
    CloseHandle(hOut);
    if (ok) {
        r.launched = true;
        DWORD wait = WaitForSingleObject(pi.hProcess, timeoutMs);
        if (wait == WAIT_TIMEOUT) {
            TerminateProcess(pi.hProcess, 1);
            r.exitCode = 1;
        } else {
            GetExitCodeProcess(pi.hProcess, &r.exitCode);
        }
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
    }
    {   // read the captured output
        FILE* f = _wfopen(utf8ToWide(outf).c_str(), L"rb");
        if (f) { char buf[4096]; size_t n; while ((n = fread(buf, 1, sizeof(buf), f)) > 0) r.text.append(buf, n); fclose(f); }
    }
    DeleteFileW(utf8ToWide(outf).c_str());
    return r;
}

// P1#21: quote a single argument for a Windows command line. Embedded quotes are
// escaped with backslashes as the CRT parser expects, so a user-supplied path
// can no longer close the quote and inject extra arguments.
static std::wstring quoteArg(const std::string& utf8) {
    std::wstring w = utf8ToWide(utf8);
    std::wstring out = L"\"";
    int backslashes = 0;
    for (wchar_t c : w) {
        if (c == L'\\') { ++backslashes; out.push_back(c); continue; }
        if (c == L'"') {
            // 2n+1 backslashes before a quote, then the quote itself.
            out.append((size_t)backslashes, L'\\');
            out.push_back(L'\\'); out.push_back(L'"');
            backslashes = 0;
            continue;
        }
        backslashes = 0;
        out.push_back(c);
    }
    out.append((size_t)backslashes, L'\\');
    out.push_back(L'"');
    return out;
}

// Join a list of arguments into one command line.
static std::wstring joinArgs(const std::vector<std::wstring>& parts) {
    std::wstring out;
    for (size_t i = 0; i < parts.size(); ++i) {
        if (i) out.push_back(L' ');
        out += parts[i];
    }
    return out;
}

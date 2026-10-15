// Statically linked bootstrap: can explain a broken package even if the main
// application's wxWidgets or Microsoft runtime DLLs are unavailable.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <string>
#include <vector>

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR command, int)
{
    const bool check_only=command && std::wstring(command)==L"--check-package";
    std::vector<wchar_t> buffer(32768);
    const DWORD length=GetModuleFileNameW(nullptr,buffer.data(),static_cast<DWORD>(buffer.size()));
    if(!length || length>=buffer.size())return 1;
    const std::wstring full(buffer.data(),length);
    const auto directory=full.substr(0,full.find_last_of(L"\\/"));
    const wchar_t* required[]={L"gc_lean_desktop.exe",L"wxbase333u_vc14x_x64.dll",
        L"wxmsw333u_core_vc14x_x64.dll",L"wxmsw333u_stc_vc14x_x64.dll",
        L"msvcp140.dll",L"msvcp140_atomic_wait.dll",L"vcruntime140.dll",L"vcruntime140_1.dll"};
    std::wstring missing;
    for(const auto* name:required){
        const DWORD attributes=GetFileAttributesW((directory+L"\\"+name).c_str());
        if(attributes==INVALID_FILE_ATTRIBUTES || (attributes&FILE_ATTRIBUTE_DIRECTORY))missing+=L"\n  "+std::wstring(name);
    }
    if(!missing.empty()){
        const auto message=L"This copy of GC Lean Correction is missing required components:"+missing+
            L"\n\nExtract the entire ZIP into a folder, then run GCLean.exe there. Keep all included DLLs beside the application. Do not run it from inside the ZIP or copy just the EXE."
            L"\n\nThe complete package includes the Microsoft C++ and wxWidgets runtimes; no separate runtime installation is normally needed. See QUICK-START.txt.";
        if(!check_only)MessageBoxW(nullptr,message.c_str(),L"GC Lean Correction - incomplete package",MB_OK|MB_ICONERROR);
        return 2;
    }
    for(std::size_t i=1;i<sizeof(required)/sizeof(required[0]);++i){
        const auto dll=directory+L"\\"+required[i];
        const auto module=LoadLibraryExW(dll.c_str(),nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_SYSTEM32);
        if(!module){
            const auto message=L"A required component could not be loaded: "+std::wstring(required[i])+
                L" (Windows error "+std::to_wstring(GetLastError())+L").\n\nExtract a fresh, complete Windows x64 package. Windows 10 or 11 is required. See QUICK-START.txt. No components were installed or changed.";
            if(!check_only)MessageBoxW(nullptr,message.c_str(),L"GC Lean Correction - component unavailable",MB_OK|MB_ICONERROR);
            return 5;
        }
        FreeLibrary(module);
    }
    if(check_only)return 0;
    // Use a full path and the package as the working directory. Do not rely on
    // development-tool PATH entries or search for arbitrary third-party DLLs.
    const auto application=directory+L"\\gc_lean_desktop.exe";
    STARTUPINFOW startup{};startup.cb=sizeof(startup);
    PROCESS_INFORMATION process{};
    if(!CreateProcessW(application.c_str(),nullptr,nullptr,nullptr,FALSE,0,nullptr,directory.c_str(),&startup,&process)){
        const auto error=GetLastError();
        const auto message=L"Windows could not start GC Lean Correction (error "+std::to_wstring(error)+
            L").\n\nThis package requires 64-bit Windows 10 or 11. Extract a fresh, complete copy of the ZIP. If the problem continues, check QUICK-START.txt and include this error number when reporting it.";
        MessageBoxW(nullptr,message.c_str(),L"GC Lean Correction - startup failed",MB_OK|MB_ICONERROR);
        return 3;
    }
    CloseHandle(process.hThread);
    // A loader failure can occur after CreateProcess succeeds. A short bounded
    // wait reports common missing/invalid DLL errors without delaying the app.
    if(WaitForSingleObject(process.hProcess,3000)==WAIT_OBJECT_0){
        DWORD code{};GetExitCodeProcess(process.hProcess,&code);
        if(code!=0){
            const auto message=L"GC Lean Correction exited during startup (code "+std::to_wstring(code)+
                L").\n\nA required component may be missing, damaged or incompatible. Re-extract the full Windows x64 package and check QUICK-START.txt. No components were installed or changed.";
            MessageBoxW(nullptr,message.c_str(),L"GC Lean Correction - startup failed",MB_OK|MB_ICONERROR);
        }
        CloseHandle(process.hProcess);return code==0?0:4;
    }
    CloseHandle(process.hProcess);return 0;
}

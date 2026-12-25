/* debugger-env-check.c: เทสต์แพตช์ 0002 (kernelbase) และ 0003 (winedbg)
 *
 * Office รายงานว่าเธรดหลักค้างด้วย RaiseException(0xe0000002) จาก APC บนเธรดหลัก
 * ถ้าไม่มีใครรับ Wine จะเปิด winedbg --auto ซึ่งพิมพ์ backtrace แล้วปล่อยให้โปรแกรมทำงานต่อ
 *
 *   debugger-env-check.exe env       ตัวแปรที่ส่งให้ debugger ต้องครบและไม่เพี้ยน
 *   debugger-env-check.exe survive   โปรแกรมต้องรอด แม้ winedbg สร้างไฟล์ชั่วคราวไม่ได้
 *
 * ต้องตั้ง WINEDEBUG ก่อนรัน เพราะบั๊กอยู่ในโค้ดที่ล้างค่านี้
 * คอมไพล์: x86_64-w64-mingw32-gcc -O2 -municode -o debugger-env-check.exe debugger-env-check.c -ladvapi32
 */
#include <windows.h>
#include <stdio.h>
#include <wchar.h>

#define AEDEBUG L"Software\\Microsoft\\Windows NT\\CurrentVersion\\AeDebug"

static void CALLBACK hang_report( ULONG_PTR arg )
{
    RaiseException( 0xe0000002, 0, 0, NULL );
}

/* เหมือน Word: exception เกิดใน APC ระหว่างที่เธรดหลักรออยู่ */
static int child( void )
{
    QueueUserAPC( hang_report, GetCurrentThread(), 0 );
    SleepEx( 1000, TRUE );
    return 42;
}

static DWORD run( const WCHAR *exe, const WCHAR *args )
{
    WCHAR cmd[MAX_PATH * 2];
    STARTUPINFOW si = { sizeof(si) };
    PROCESS_INFORMATION pi;
    DWORD code = ~0u;

    swprintf( cmd, ARRAYSIZE(cmd), L"\"%ls\" %ls", exe, args );
    if (!CreateProcessW( NULL, cmd, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi )) return code;
    if (WaitForSingleObject( pi.hProcess, 90000 )) TerminateProcess( pi.hProcess, 99 );
    GetExitCodeProcess( pi.hProcess, &code );
    CloseHandle( pi.hThread );
    CloseHandle( pi.hProcess );
    return code;
}

/* ทำหน้าที่แทน winedbg: ตรวจ environment ที่ได้รับ แล้วเขียนจำนวนตัวแปรที่ผิดลง registry */
static int fake_debugger( const WCHAR *event )
{
    WCHAR name[32], want[32], value[256];
    DWORD i, bad = 0;
    HKEY key;

    for (i = 0; i < 200; i++)
    {
        swprintf( name, ARRAYSIZE(name), L"CHECK_%03u", (unsigned int)i );
        swprintf( want, ARRAYSIZE(want), L"value-%03u-end", (unsigned int)i );
        if (!GetEnvironmentVariableW( name, value, ARRAYSIZE(value) ) || wcscmp( value, want )) bad++;
    }
    if (GetEnvironmentVariableW( L"WINEDEBUG", value, ARRAYSIZE(value) )) bad++;  /* ต้องว่าง */
    if (!RegCreateKeyW( HKEY_CURRENT_USER, L"Software\\debugger-env-check", &key ))
        RegSetValueExW( key, L"bad", 0, REG_DWORD, (BYTE *)&bad, sizeof(bad) );
    SetEvent( (HANDLE)(ULONG_PTR)wcstoul( event, NULL, 10 ) );
    return 0;
}

static int test_env( const WCHAR *exe )
{
    WCHAR old[256] = L"", debugger[MAX_PATH + 32], name[32], value[32];
    DWORD i, bad = ~0u, size;
    HKEY key;

    if (RegOpenKeyExW( HKEY_LOCAL_MACHINE, AEDEBUG, 0, KEY_ALL_ACCESS, &key ))
    {
        printf( "FAIL cannot open AeDebug\n" );
        return 1;
    }
    size = sizeof(old) - sizeof(WCHAR);
    RegQueryValueExW( key, L"Debugger", NULL, NULL, (BYTE *)old, &size );
    swprintf( debugger, ARRAYSIZE(debugger), L"\"%ls\" debugger %%ld %%ld", exe );
    RegSetValueExW( key, L"Debugger", 0, REG_SZ, (BYTE *)debugger, (wcslen(debugger) + 1) * sizeof(WCHAR) );
    RegDeleteKeyW( HKEY_CURRENT_USER, L"Software\\debugger-env-check" );

    for (i = 0; i < 200; i++)
    {
        swprintf( name, ARRAYSIZE(name), L"CHECK_%03u", (unsigned int)i );
        swprintf( value, ARRAYSIZE(value), L"value-%03u-end", (unsigned int)i );
        SetEnvironmentVariableW( name, value );
    }
    run( exe, L"child" );
    RegSetValueExW( key, L"Debugger", 0, REG_SZ, (BYTE *)old, (wcslen(old) + 1) * sizeof(WCHAR) );
    RegCloseKey( key );

    size = sizeof(bad);
    RegGetValueW( HKEY_CURRENT_USER, L"Software\\debugger-env-check", L"bad", RRF_RT_REG_DWORD, NULL, &bad, &size );
    if (bad == ~0u) printf( "FAIL debugger did not run\n" );
    else if (bad) printf( "FAIL %lu damaged variable(s) in the debugger's environment\n", bad );
    else printf( "env ok\n" );
    return bad != 0;
}

static int test_survive( const WCHAR *exe )
{
    DWORD code;
    int failed = 0;

    code = run( exe, L"child" );
    printf( "%s after a hang report (exit %lx)\n", code == 42 ? "survived" : "FAIL died", code );
    failed |= code != 42;

    /* TEMP ใช้ไม่ได้: winedbg ต้องยอมแพ้โดยไม่ฆ่าโปรแกรมที่ attach อยู่ */
    SetEnvironmentVariableW( L"TMP", L"C:\\no-such-folder" );
    SetEnvironmentVariableW( L"TEMP", L"C:\\no-such-folder" );
    code = run( exe, L"child" );
    printf( "%s when winedbg has no temp folder (exit %lx)\n", code == 42 ? "survived" : "FAIL died", code );
    failed |= code != 42;
    if (!failed) printf( "survive ok\n" );
    return failed;
}

int wmain( int argc, WCHAR **argv )
{
    WCHAR exe[MAX_PATH], value[256];

    GetModuleFileNameW( NULL, exe, ARRAYSIZE(exe) );
    if (argc > 1 && !wcscmp( argv[1], L"child" )) return child();
    if (argc > 3 && !wcscmp( argv[1], L"debugger" )) return fake_debugger( argv[3] );
    if (!GetEnvironmentVariableW( L"WINEDEBUG", value, ARRAYSIZE(value) ))
    {
        printf( "FAIL set WINEDEBUG (for example fixme-all) before running this\n" );
        return 1;
    }
    if (argc > 1 && !wcscmp( argv[1], L"env" )) return test_env( exe );
    if (argc > 1 && !wcscmp( argv[1], L"survive" )) return test_survive( exe );
    printf( "usage: debugger-env-check env|survive\n" );
    return 2;
}

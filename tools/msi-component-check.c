/* msi-component-check.c: ทดสอบแพตช์ 0007
 *
 * Excel ถามที่อยู่ของ ExcelCopilot.js ด้วย MsiGetComponentPathW โดยส่งรหัสผลิตภัณฑ์เป็นสตริงว่าง
 * โปรแกรมนี้สร้าง Office แบบ Click-to-Run ปลอมใน C:\oow-c2r แล้วถามแบบเดียวกัน
 *
 * LGPL-2.1-or-later
 */
#include <windows.h>
#include <msi.h>
#include <stdio.h>

#define ROOT      L"C:\\oow-c2r"
#define PRODUCT   L"{11111111-2222-3333-4444-555555555555}"
#define COMPONENT L"{AAAAAAAA-BBBB-CCCC-DDDD-EEEEEEEEEEEE}"
#define MISSING   L"{AAAAAAAA-BBBB-CCCC-DDDD-000000000000}"
#define MANIFEST  ROOT L"\\root\\Integration\\C2RManifest.test.xml"
#define TARGET    ROOT L"\\root\\Office16\\part\\"

static const WCHAR manifest[] =
    L"\xfeff<?xml version=\"1.0\" encoding=\"utf-16\"?>\r\n"
    L"<Package ProductCode=\"" PRODUCT L"\" Platform=\"x64\">\r\n"
    L"<Component ComponentId=\"" COMPONENT L"\"></Component>\r\n"
    L"<Component ComponentId=\"" COMPONENT L"\" KeyPath=\"%SFT_PROGRAM_FILES_X64%\\Microsoft Office\\Office16\\part\\\"></Component>\r\n"
    L"</Package>\r\n";

static int failures;

static void check( const char *name, const WCHAR *product, const WCHAR *component, INSTALLSTATE want, const WCHAR *want_path )
{
    WCHAR path[MAX_PATH] = L"";
    DWORD size = MAX_PATH;
    INSTALLSTATE state = MsiGetComponentPathW( product, component, path, &size );
    BOOL ok = state == want && (!want_path || !lstrcmpiW( path, want_path ));

    printf( "%s %s: state %d path %ls\n", ok ? "PASS" : "FAIL", name, state, path );
    if (!ok) failures++;
}

int main(void)
{
    static const WCHAR * const dirs[] = { ROOT, ROOT L"\\root", ROOT L"\\root\\Integration",
                                          ROOT L"\\root\\Office16", ROOT L"\\root\\Office16\\part" };
    HANDLE file;
    DWORD written;
    HKEY key;
    int i;

    for (i = 0; i < 5; i++) CreateDirectoryW( dirs[i], NULL );
    file = CreateFileW( MANIFEST, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL );
    if (file == INVALID_HANDLE_VALUE) return 2;
    WriteFile( file, manifest, sizeof(manifest) - sizeof(WCHAR), &written, NULL );
    CloseHandle( file );
    if (RegCreateKeyExW( HKEY_LOCAL_MACHINE, L"Software\\Microsoft\\Office\\ClickToRun\\Configuration", 0, NULL, 0,
                         KEY_ALL_ACCESS, NULL, &key, NULL )) return 2;
    if (!RegQueryValueExW( key, L"InstallationPath", NULL, NULL, NULL, NULL ))
    {
        printf( "Office is installed here, not touching it\n" );
        return 2;
    }
    RegSetValueExW( key, L"InstallationPath", 0, REG_SZ, (const BYTE *)ROOT, sizeof(ROOT) );

    check( "with the product code", PRODUCT, COMPONENT, INSTALLSTATE_LOCAL, TARGET );
    check( "with an empty product code", L"", COMPONENT, INSTALLSTATE_LOCAL, TARGET );
    check( "unknown component stays an error", L"", MISSING, INSTALLSTATE_INVALIDARG, NULL );

    RegDeleteValueW( key, L"InstallationPath" );
    check( "without Office it stays an error", L"", COMPONENT, INSTALLSTATE_INVALIDARG, NULL );
    RegCloseKey( key );
    DeleteFileW( MANIFEST );
    for (i = 4; i >= 0; i--) RemoveDirectoryW( dirs[i] );
    if (!failures) printf( "msi component ok\n" );
    return failures != 0;
}

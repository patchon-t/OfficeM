/* reg-notify-check.c: ทดสอบแพตช์ 0006
 *
 * App-V ของ Office ดัก NtNotifyChangeKey จำที่อยู่ของ IO_STATUS_BLOCK ไว้ แล้วให้ work item เขียน 16 ไบต์
 * กลับไปเมื่อคีย์เปลี่ยนหรือถูกปิด ถ้า kernelbase ส่งที่อยู่บน stack ของฟังก์ชันที่จบไปแล้ว
 * การเขียนนั้นจะทับ stack ของโค้ดที่กำลังทำงาน โปรแกรมนี้ดักแบบเดียวกันแล้วดูว่าได้ที่อยู่แบบไหน
 *
 * LGPL-2.1-or-later
 */
#include <windows.h>
#include <winternl.h>
#include <stdio.h>
#include <string.h>

typedef NTSTATUS (WINAPI *notify_multiple)( HANDLE, ULONG, OBJECT_ATTRIBUTES *, HANDLE, void *, void *,
                                            IO_STATUS_BLOCK *, ULONG, BOOLEAN, void *, ULONG, BOOLEAN );
static notify_multiple pNtNotifyChangeMultipleKeys;
static IO_STATUS_BLOCK *caller, internal;

static NTSTATUS WINAPI hook( HANDLE key, HANDLE event, void *apc, void *ctx, IO_STATUS_BLOCK *io, ULONG filter,
                             BOOLEAN subtree, void *buffer, ULONG len, BOOLEAN async )
{
    caller = io;
    return pNtNotifyChangeMultipleKeys( key, 0, NULL, event, apc, ctx, &internal, filter, subtree, buffer, len, async );
}

int main(void)
{
    HMODULE ntdll = GetModuleHandleW( L"ntdll.dll" );
    BYTE *target = (BYTE *)GetProcAddress( ntdll, "NtNotifyChangeKey" );
    BYTE jump[12] = { 0x48, 0xb8, 0, 0, 0, 0, 0, 0, 0, 0, 0xff, 0xe0 }; /* mov rax,hook; jmp rax */
    void *addr = hook;
    ULONG_PTR low, high;
    HANDLE event;
    DWORD old;
    HKEY key;
    LSTATUS ret;

    pNtNotifyChangeMultipleKeys = (notify_multiple)(void *)GetProcAddress( ntdll, "NtNotifyChangeMultipleKeys" );
    memcpy( jump + 2, &addr, sizeof(addr) );
    if (!VirtualProtect( target, sizeof(jump), PAGE_EXECUTE_READWRITE, &old )) return 2;
    memcpy( target, jump, sizeof(jump) );
    FlushInstructionCache( GetCurrentProcess(), target, sizeof(jump) );

    event = CreateEventW( NULL, FALSE, FALSE, NULL );
    if (RegCreateKeyW( HKEY_CURRENT_USER, L"Software\\OfficeOnWineTest", &key )) return 2;
    ret = RegNotifyChangeKeyValue( key, TRUE, REG_NOTIFY_CHANGE_NAME, event, TRUE );
    if (ret || !caller) { printf( "setup failed ret %ld caller %p\n", ret, caller ); return 2; }

    GetCurrentThreadStackLimits( &low, &high );
    if ((ULONG_PTR)caller >= low && (ULONG_PTR)caller < high)
    {
        printf( "status block %p is on the stack %p-%p\n", caller, (void *)low, (void *)high );
        return 1;
    }
    RegCloseKey( key );
    if (WaitForSingleObject( event, 5000 )) { printf( "no notification on close\n" ); return 1; }
    *caller = internal; /* App-V ทำแบบนี้จาก work item */
    RegDeleteKeyW( HKEY_CURRENT_USER, L"Software\\OfficeOnWineTest" );
    printf( "notify ok\n" );
    return 0;
}

/* window-ui-check.c: เทสต์หน้าต่างแบบที่ Office ใช้ โดยอ่านสีจากหน้าจอจริง
 *
 * หน้าต่างลูก, หน้าต่างลูกแบบ layered จากอีกเธรด (ริบบอนและเนื้อเอกสารของ Office), popup, เมนู,
 * กล่องโต้ตอบ, ย่อ/ขยาย และสลับโฟกัส หลังแต่ละขั้นต้องไม่มีจุดดำค้างบนหน้าต่าง
 * ผ่านบน Xvfb ไม่ได้แปลว่า Word หรือ KDE Wayland ใช้ได้
 *
 *   x86_64-w64-mingw32-gcc -O2 -Wall -municode -o window-ui-check.exe window-ui-check.c -luser32 -lgdi32
 *   wine window-ui-check.exe       ต้องมี window manager เช่น xfwm4
 *                                  (openbox ไม่ขยายหน้าต่างของ Wine เต็มจอ ข้อ maximize จึงล้ม)
 *
 * พิมพ์ "all checks passed" เมื่อผ่านทุกข้อ
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>

#define MAIN_COLOR  RGB(0x20, 0x60, 0xc0)
#define CHILD_COLOR RGB(0x20, 0xa0, 0x40)
#define LAYER_COLOR RGB(0xc0, 0x80, 0x20)
#define POPUP_COLOR RGB(0xa0, 0x20, 0xa0)
#define OTHER_COLOR RGB(0xe0, 0xe0, 0x60)

static int failures;
static HWND main_window, child, layer, menu_window;
static HANDLE layer_ready;
static DWORD layer_thread_id;
static int menu_command;

static void check( BOOL ok, const char *name )
{
    printf( "%s %s\n", ok ? "PASS" : "FAIL", name );
    fflush( stdout );
    if (!ok) failures++;
}

static void pump( DWORD ms )
{
    DWORD end = GetTickCount() + ms;
    MSG msg;

    do
    {
        while (PeekMessageW( &msg, 0, 0, 0, PM_REMOVE ))
        {
            TranslateMessage( &msg );
            DispatchMessageW( &msg );
        }
        MsgWaitForMultipleObjects( 0, NULL, FALSE, 10, QS_ALLINPUT );
    } while ((LONG)(end - GetTickCount()) > 0);
}

/* รอไม่เกิน 4 วินาทีให้เงื่อนไขเป็นจริง */
#define WAIT_FOR(cond) ({ int i_; for (i_ = 0; i_ < 80 && !(cond); i_++) pump( 50 ); (cond) != 0; })

static BOOL near_color( COLORREF a, COLORREF b )
{
    return a != CLR_INVALID && abs( GetRValue(a) - GetRValue(b) ) < 12 &&
           abs( GetGValue(a) - GetGValue(b) ) < 12 && abs( GetBValue(a) - GetBValue(b) ) < 12;
}

/* สีที่เห็นบนหน้าจอ ณ จุด x,y ในพื้นที่ client ของ hwnd */
static COLORREF seen( HWND hwnd, int x, int y )
{
    POINT pt = { x, y };
    HDC dc = GetDC( 0 );
    COLORREF color;

    ClientToScreen( hwnd, &pt );
    color = GetPixel( dc, pt.x, pt.y );
    ReleaseDC( 0, dc );
    return color;
}

/* จำนวนจุดดำสนิทบนพื้นที่ client ไม่มีส่วนไหนของเทสต์วาดสีดำ */
static int black_pixels( HWND hwnd )
{
    BITMAPINFO info = {{ sizeof(info.bmiHeader), 0, 0, 1, 32, BI_RGB }};
    POINT pt = { 0, 0 };
    int i, count = 0;
    HDC screen, dc;
    HBITMAP bitmap;
    DWORD *bits;
    RECT rect;

    GetClientRect( hwnd, &rect );
    if (IsRectEmpty( &rect )) return -1;
    ClientToScreen( hwnd, &pt );
    info.bmiHeader.biWidth = rect.right;
    info.bmiHeader.biHeight = -rect.bottom;
    screen = GetDC( 0 );
    dc = CreateCompatibleDC( screen );
    bitmap = CreateDIBSection( dc, &info, DIB_RGB_COLORS, (void **)&bits, NULL, 0 );
    SelectObject( dc, bitmap );
    BitBlt( dc, 0, 0, rect.right, rect.bottom, screen, pt.x, pt.y, SRCCOPY );
    GdiFlush();
    for (i = 0; i < rect.right * rect.bottom; i++) if (!(bits[i] & 0xffffff)) count++;
    DeleteDC( dc );
    DeleteObject( bitmap );
    ReleaseDC( 0, screen );
    return count;
}

static BOOL content_ok( void )
{
    return near_color( seen( main_window, 300, 300 ), MAIN_COLOR ) &&
           near_color( seen( main_window, 60, 60 ), CHILD_COLOR ) &&
           near_color( seen( main_window, 260, 60 ), LAYER_COLOR ) &&
           !black_pixels( main_window );
}

static LRESULT CALLBACK window_proc( HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam )
{
    if (msg == WM_ERASEBKGND)
    {
        HBRUSH brush = CreateSolidBrush( (COLORREF)GetWindowLongPtrW( hwnd, GWLP_USERDATA ) );
        RECT rect;

        GetClientRect( hwnd, &rect );
        FillRect( (HDC)wparam, &rect, brush );
        DeleteObject( brush );
        return 1;
    }
    if (msg == WM_COMMAND) menu_command = LOWORD(wparam);
    return DefWindowProcW( hwnd, msg, wparam, lparam );
}

static HWND create( DWORD ex_style, DWORD style, int x, int y, int w, int h, HWND parent, COLORREF color )
{
    HWND hwnd = CreateWindowExW( ex_style, L"ui_check", L"window-ui-check", style & ~WS_VISIBLE,
                                 x, y, w, h, parent, 0, GetModuleHandleW( NULL ), NULL );
    SetWindowLongPtrW( hwnd, GWLP_USERDATA, color );
    if (style & WS_VISIBLE) ShowWindow( hwnd, style & WS_POPUP ? SW_SHOWNOACTIVATE : SW_SHOW );
    return hwnd;
}

/* Office วาดริบบอนและเอกสารบนหน้าต่างลูกแบบ layered ที่เป็นของเธรดอื่น */
static DWORD WINAPI layer_thread( void *arg )
{
    BITMAPINFO info = {{ sizeof(info.bmiHeader), 100, -100, 1, 32, BI_RGB }};
    BLENDFUNCTION blend = { AC_SRC_OVER, 0, 255, AC_SRC_ALPHA };
    HDC dc = CreateCompatibleDC( 0 );
    POINT origin = { 0, 0 };
    SIZE size = { 100, 100 };
    HBITMAP bitmap;
    DWORD *bits;
    MSG msg;
    int i;

    layer = CreateWindowExW( WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE, L"ui_check", L"",
                             WS_CHILD | WS_VISIBLE, 210, 10, 100, 100, main_window, 0, 0, NULL );
    bitmap = CreateDIBSection( dc, &info, DIB_RGB_COLORS, (void **)&bits, NULL, 0 );
    for (i = 0; i < 100 * 100; i++)
        bits[i] = 0xff000000 | GetRValue(LAYER_COLOR) << 16 | GetGValue(LAYER_COLOR) << 8 | GetBValue(LAYER_COLOR);
    SelectObject( dc, bitmap );
    UpdateLayeredWindow( layer, 0, NULL, &size, dc, &origin, 0, &blend, ULW_ALPHA );
    SetEvent( layer_ready );
    while (GetMessageW( &msg, 0, 0, 0 ) > 0) DispatchMessageW( &msg );
    DestroyWindow( layer );
    DeleteDC( dc );
    DeleteObject( bitmap );
    return 0;
}

static void CALLBACK menu_timer( HWND hwnd, UINT msg, UINT_PTR id, DWORD time )
{
    static int step;
    RECT rect;

    menu_window = FindWindowW( L"#32768", NULL );
    if (!menu_window || !IsWindowVisible( menu_window )) return;
    if (step++ == 2)
    {
        GetWindowRect( menu_window, &rect );
        check( rect.right - rect.left > 20 && rect.bottom - rect.top > 20, "menu window has a size" );
        PostMessageW( hwnd, WM_KEYDOWN, VK_DOWN, 0 );
        PostMessageW( hwnd, WM_KEYDOWN, VK_RETURN, 0 );
    }
    if (step > 40) EndMenu();
}

static INT_PTR CALLBACK dialog_proc( HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam )
{
    if (msg == WM_INITDIALOG) SetTimer( hwnd, 1, 700, NULL );
    if (msg == WM_TIMER)
    {
        KillTimer( hwnd, 1 );
        check( !IsWindowEnabled( main_window ), "dialog disables its owner" );
        check( GetForegroundWindow() == hwnd, "dialog is in the foreground" );
        EndDialog( hwnd, 7 );
    }
    return msg == WM_INITDIALOG;
}

int wmain( void )
{
    struct { DLGTEMPLATE tmpl; WORD menu, class, title; } dialog = {{ 0 }};
    WNDCLASSW class = { 0 };
    RECT before, after, rect;
    HWND popup, other;
    HANDLE thread;
    HMENU menu;
    int i;

    class.lpfnWndProc = window_proc;
    class.hInstance = GetModuleHandleW( NULL );
    class.hCursor = LoadCursorW( 0, (const WCHAR *)IDC_ARROW );
    class.lpszClassName = L"ui_check";
    RegisterClassW( &class );

    main_window = create( 0, WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN | WS_VISIBLE, 80, 80, 640, 480, 0, MAIN_COLOR );
    child = create( 0, WS_CHILD | WS_VISIBLE, 10, 10, 100, 100, main_window, CHILD_COLOR );
    layer_ready = CreateEventW( NULL, FALSE, FALSE, NULL );
    thread = CreateThread( NULL, 0, layer_thread, NULL, 0, &layer_thread_id );
    while (MsgWaitForMultipleObjects( 1, &layer_ready, FALSE, INFINITE, QS_ALLINPUT ) != WAIT_OBJECT_0) pump( 1 );
    check( WAIT_FOR( content_ok() ), "main, child and layered child windows are drawn" );

    /* แพตช์ 0004: หน้าต่างแม่วาดซ้ำแล้วลูกแบบ layered ต้องไม่หาย */
    InvalidateRect( main_window, NULL, TRUE );
    UpdateWindow( main_window );
    pump( 300 );
    check( content_ok(), "layered child stays after its parent repaints" );

    SetWindowPos( child, 0, 10, 130, 0, 0, SWP_NOSIZE | SWP_NOZORDER );
    check( WAIT_FOR( near_color( seen( main_window, 60, 180 ), CHILD_COLOR ) &&
                     near_color( seen( main_window, 60, 60 ), MAIN_COLOR ) ), "moved child leaves nothing behind" );
    SetWindowPos( child, 0, 10, 10, 0, 0, SWP_NOSIZE | SWP_NOZORDER );
    check( WAIT_FOR( content_ok() ), "child moves back" );

    GetWindowRect( main_window, &rect );
    popup = create( WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, WS_POPUP | WS_VISIBLE, rect.left + 250, rect.top + 250,
                    150, 100, main_window, POPUP_COLOR );
    check( WAIT_FOR( near_color( seen( popup, 50, 50 ), POPUP_COLOR ) ), "popup is on top of its owner" );
    check( GetForegroundWindow() == main_window, "popup does not take the focus" );
    DestroyWindow( popup );
    check( WAIT_FOR( content_ok() ), "closed popup leaves nothing behind" );

    menu = CreatePopupMenu();
    AppendMenuW( menu, MF_STRING, 11, L"\x0e2b\x0e19\x0e36\x0e48\x0e07" );
    AppendMenuW( menu, MF_STRING, 12, L"\x0e2a\x0e2d\x0e07" );
    SetTimer( main_window, 2, 100, menu_timer );
    TrackPopupMenu( menu, TPM_LEFTALIGN, rect.left + 200, rect.top + 200, 0, main_window, NULL );
    KillTimer( main_window, 2 );
    pump( 100 );
    check( menu_command == 11, "menu opens and returns the chosen item" );
    DestroyMenu( menu );
    check( WAIT_FOR( content_ok() ), "closed menu leaves nothing behind" );

    dialog.tmpl.style = WS_POPUP | WS_CAPTION | WS_VISIBLE | DS_MODALFRAME;
    dialog.tmpl.x = dialog.tmpl.y = 40;
    dialog.tmpl.cx = 120;
    dialog.tmpl.cy = 60;
    check( DialogBoxIndirectParamW( 0, &dialog.tmpl, main_window, dialog_proc, 0 ) == 7, "dialog returns" );
    check( IsWindowEnabled( main_window ) && WAIT_FOR( GetForegroundWindow() == main_window ),
           "owner gets the focus back after a dialog" );
    check( WAIT_FOR( content_ok() ), "closed dialog leaves nothing behind" );

    GetWindowRect( main_window, &before );
    for (i = 0; i < 3; i++)
    {
        ShowWindow( main_window, SW_MINIMIZE );
        if (!WAIT_FOR( IsIconic( main_window ) )) break;
        pump( 200 );
        ShowWindow( main_window, SW_RESTORE );
        if (!WAIT_FOR( !IsIconic( main_window ) && content_ok() )) break;
    }
    GetWindowRect( main_window, &after );
    check( i == 3, "minimize and restore 3 times without black areas" );
    check( EqualRect( &before, &after ), "restore keeps position and size" );

    ShowWindow( main_window, SW_MAXIMIZE );
    check( WAIT_FOR( IsZoomed( main_window ) && content_ok() ), "maximize without black areas" );
    GetWindowRect( main_window, &rect );
    check( rect.right - rect.left > before.right - before.left, "maximize makes the window larger" );
    ShowWindow( main_window, SW_RESTORE );
    check( WAIT_FOR( !IsZoomed( main_window ) && content_ok() ), "restore from maximized without black areas" );

    other = create( 0, WS_OVERLAPPEDWINDOW | WS_VISIBLE, 120, 120, 500, 400, 0, OTHER_COLOR );
    for (i = 0; i < 5; i++)
    {
        SetForegroundWindow( other );
        if (!WAIT_FOR( GetForegroundWindow() == other && near_color( seen( other, 200, 200 ), OTHER_COLOR ) &&
                       !black_pixels( other ) )) break;
        SetForegroundWindow( main_window );
        if (!WAIT_FOR( GetForegroundWindow() == main_window && GetFocus() == main_window && content_ok() )) break;
    }
    check( i == 5, "switch between two windows 5 times without black areas" );
    DestroyWindow( other );

    PostThreadMessageW( layer_thread_id, WM_QUIT, 0, 0 );
    while (MsgWaitForMultipleObjects( 1, &thread, FALSE, 5000, QS_ALLINPUT ) == WAIT_OBJECT_0 + 1) pump( 1 );
    check( WAIT_FOR( near_color( seen( main_window, 260, 60 ), MAIN_COLOR ) ), "closed layered child leaves nothing behind" );
    DestroyWindow( main_window );

    if (failures) printf( "%d check(s) failed\n", failures );
    else printf( "all checks passed\n" );
    return failures != 0;
}

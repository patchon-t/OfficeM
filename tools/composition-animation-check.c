/*
 * composition-animation-check.exe: do Windows.UI.Composition key frame animations move?
 *
 * Shows a red square through a DesktopWindowTarget, animates its Opacity and then its Offset for
 * one second each, and reads the pixels back from the screen while they run. Wine's StartAnimation
 * used to jump to the final value, which fails here because no frame shows a value in between.
 * Also checks that a scoped batch reports Completed after its animation, not when it is ended.
 *
 *   tools/build-check.sh BRINGUP_DIR composition-animation-check.exe
 *   wine composition-animation-check.exe
 *
 * Prints "all checks passed" on success.
 *
 * Copyright (C) 2026 office-on-wine contributors
 * SPDX-License-Identifier: LGPL-2.1-or-later
 */
#define COBJMACROS
#include <stdarg.h>
#include <stdio.h>
#include "windef.h"
#include "winbase.h"
#include "wingdi.h"
#include "winuser.h"
#include "initguid.h"
#include "winstring.h"
#include "roapi.h"
#define WIDL_using_Windows_Foundation
#define WIDL_using_Windows_Foundation_Collections
#include "windows.foundation.h"
#define WIDL_using_Windows_Foundation_Numerics
#include "windows.foundation.numerics.h"
#define WIDL_using_Windows_UI
#include "windows.ui.h"
#define WIDL_using_Windows_UI_Core
#define WIDL_using_Windows_UI_Composition
#include "windows.ui.composition.h"
#define WIDL_using_Windows_UI_Composition_Desktop
#include "windows.ui.composition.interop.h"
#define WIDL_using_Windows_UI_Composition_Core
#include "windows.ui.composition.core.h"

/* not in Wine's headers; only put_Duration is used here */
struct key_frame_animation_iface;
struct key_frame_animation_vtbl
{
    HRESULT (WINAPI *QueryInterface)( struct key_frame_animation_iface *iface, REFIID iid, void **out );
    ULONG (WINAPI *AddRef)( struct key_frame_animation_iface *iface );
    ULONG (WINAPI *Release)( struct key_frame_animation_iface *iface );
    void *inspectable[3];
    void *delay_time[2];
    void *get_Duration;
    HRESULT (WINAPI *put_Duration)( struct key_frame_animation_iface *iface, TimeSpan value );
};
struct key_frame_animation_iface
{
    const struct key_frame_animation_vtbl *lpVtbl;
};
static const GUID key_frame_animation_iid =
    {0x126e7f22,0x3ae9,0x4540,{0x9a,0x8a,0xde,0xae,0x8a,0x4a,0x4a,0x84}};

/* Any WinRT interface by method index, for the ones Office uses that are not in Wine's headers. The first
 * method after IInspectable is 6. */
#define CALL(iface, index, type) ((HRESULT (WINAPI *)type)(*(void ***)(iface))[index])
static const GUID compositor2_iid = {0x735081dc,0x5e24,0x45da,{0xa3,0x8f,0xe3,0x2c,0xc3,0x49,0xa9,0xa0}};
static const GUID compositor5_iid = {0x48ea31ad,0x7fcd,0x4076,{0xa7,0x9c,0x90,0xcc,0x4b,0x85,0x2c,0x9b}};
static const GUID compositor6_iid = {0x7a38b2bd,0xcec8,0x4eeb,{0x83,0x0f,0xd8,0xd0,0x7a,0xed,0xeb,0xc3}};
static const GUID sprite_visual2_iid = {0x588c9664,0x997a,0x4850,{0x91,0xfe,0x53,0xcb,0x58,0xf8,0x1c,0xe9}};
static const GUID shadow_iid = {0x329e52e2,0x4335,0x49cc,{0xb1,0x4a,0x37,0x78,0x2d,0x10,0xf0,0xc4}};
static const GUID drop_shadow2_iid = {0x6c4218bc,0x15b9,0x4c2d,{0x8d,0x4a,0x07,0x67,0xdf,0x11,0x97,0x7a}};

static int failures;
#define CHECK(cond, ...) do { printf( "%s ", (cond) ? "PASS" : "FAIL" ); printf( __VA_ARGS__ ); \
        printf( "\n" ); fflush( stdout ); if (!(cond)) ++failures; } while (0)
#define MUST(expr) do { HRESULT hr_ = (expr); if (FAILED(hr_)) { \
        printf( "FAIL %s returned %#lx\n", #expr, (unsigned long)hr_ ); return 1; } } while (0)

static HWND window;

static void pump( DWORD ms )
{
    DWORD end = GetTickCount() + ms;
    MSG msg;

    do
    {
        while (PeekMessageW( &msg, 0, 0, 0, PM_REMOVE )) DispatchMessageW( &msg );
        MsgWaitForMultipleObjects( 0, NULL, FALSE, 5, QS_ALLINPUT );
    } while ((LONG)(end - GetTickCount()) > 0);
}

/* how red a client pixel is on screen, 0 (the white window) to 255 */
static int redness( int x, int y )
{
    POINT pt = {x, y};
    HDC dc = GetDC( NULL );
    COLORREF color;

    ClientToScreen( window, &pt );
    color = GetPixel( dc, pt.x, pt.y );
    ReleaseDC( NULL, dc );
    return color == CLR_INVALID ? -1 : 255 - GetGValue( color );
}

/* left edge of the square on the middle row, or -1 */
static int square_left(void)
{
    int x;
    for (x = 0; x < 400; x += 2) if (redness( x, 50 ) > 128) return x;
    return -1;
}

static HSTRING string( const WCHAR *text )
{
    HSTRING ret = NULL;
    WindowsCreateString( text, lstrlenW( text ), &ret );
    return ret;
}

static LONG completed;

static HRESULT WINAPI handler_QueryInterface(
        ITypedEventHandler_IInspectable_CompositionBatchCompletedEventArgs *iface, REFIID iid, void **out )
{
    *out = iface;
    return S_OK;
}
static ULONG WINAPI handler_AddRef( ITypedEventHandler_IInspectable_CompositionBatchCompletedEventArgs *iface )
{
    return 2;
}
static ULONG WINAPI handler_Release( ITypedEventHandler_IInspectable_CompositionBatchCompletedEventArgs *iface )
{
    return 1;
}
static HRESULT WINAPI handler_Invoke( ITypedEventHandler_IInspectable_CompositionBatchCompletedEventArgs *iface,
        IInspectable *sender, ICompositionBatchCompletedEventArgs *args )
{
    ++completed;
    return S_OK;
}
static ITypedEventHandler_IInspectable_CompositionBatchCompletedEventArgsVtbl handler_vtbl =
{
    handler_QueryInterface, handler_AddRef, handler_Release, handler_Invoke
};
static ITypedEventHandler_IInspectable_CompositionBatchCompletedEventArgs handler = {&handler_vtbl};

/* the calls Office makes for a shadow and for a rounded or round visual */
static int shadow_and_clip( ICompositor *compositor, ICompositorController *controller, ISpriteVisual *sprite,
                            IVisual *visual )
{
    struct Vector2 radius = {40.0f, 40.0f}, zero = {0.0f, 0.0f}, size = {100.0f, 100.0f}, center = {50.0f, 50.0f};
    struct Vector3 shift = {100.0f, 0.0f, 0.0f}, down = {0.0f, 0.0f, 0.0f};
    IInspectable *compositor2, *compositor5, *compositor6, *drop, *drop2, *shadow, *sprite2, *geometry, *clip;
    Color black = {255, 0, 0, 0};
    int near_edge, middle, far_away, corner, inside, edge;
    ICompositionClip *base;

    MUST( IVisual_put_Offset( visual, shift ) );
    MUST( ICompositor_QueryInterface( compositor, &compositor2_iid, (void **)&compositor2 ) );
    MUST( CALL( compositor2, 10, (void *, IInspectable **) )( compositor2, &drop ) );
    MUST( ISpriteVisual_QueryInterface( sprite, &sprite_visual2_iid, (void **)&sprite2 ) );
    MUST( IInspectable_QueryInterface( drop, &shadow_iid, (void **)&shadow ) );
    MUST( CALL( sprite2, 7, (void *, void *) )( sprite2, shadow ) );
    MUST( CALL( drop, 15, (void *, FLOAT) )( drop, 1.0f ) );
    MUST( CALL( drop, 7, (void *, FLOAT) )( drop, 20.0f ) );
    MUST( CALL( drop, 9, (void *, Color) )( drop, black ) );
    MUST( CALL( drop, 13, (void *, struct Vector3) )( drop, down ) );
    MUST( IInspectable_QueryInterface( drop, &drop_shadow2_iid, (void **)&drop2 ) );
    MUST( CALL( drop2, 7, (void *, int) )( drop2, 0 ) );
    MUST( ICompositorController_Commit( controller ) );
    pump( 300 );
    near_edge = redness( 97, 50 );
    middle = redness( 90, 50 );
    far_away = redness( 60, 50 );
    CHECK( near_edge > middle && middle > 10 && near_edge < 200 && !far_away && redness( 150, 50 ) > 250,
           "shadow fades from the edge: %d, %d, %d", near_edge, middle, far_away );
    MUST( CALL( sprite2, 7, (void *, void *) )( sprite2, NULL ) );

    /* rounded rectangle, then ellipse */
    MUST( ICompositor_QueryInterface( compositor, &compositor5_iid, (void **)&compositor5 ) );
    MUST( ICompositor_QueryInterface( compositor, &compositor6_iid, (void **)&compositor6 ) );
    MUST( CALL( compositor5, 20, (void *, IInspectable **) )( compositor5, &geometry ) );
    MUST( CALL( geometry, 9, (void *, struct Vector2) )( geometry, zero ) );
    MUST( CALL( geometry, 11, (void *, struct Vector2) )( geometry, size ) );
    MUST( CALL( geometry, 7, (void *, struct Vector2) )( geometry, radius ) );
    MUST( CALL( compositor6, 7, (void *, void *, IInspectable **) )( compositor6, geometry, &clip ) );
    MUST( IInspectable_QueryInterface( clip, &IID_ICompositionClip, (void **)&base ) );
    MUST( IVisual_put_Clip( visual, base ) );
    MUST( ICompositorController_Commit( controller ) );
    pump( 300 );
    corner = redness( 104, 4 );
    inside = redness( 150, 50 );
    edge = redness( 150, 3 );
    CHECK( !corner && inside > 250 && edge > 250, "rounded clip: corner %d, middle %d, top edge %d", corner, inside, edge );

    MUST( CALL( compositor5, 14, (void *, IInspectable **) )( compositor5, &geometry ) );
    MUST( CALL( geometry, 7, (void *, struct Vector2) )( geometry, center ) );
    MUST( CALL( geometry, 9, (void *, struct Vector2) )( geometry, radius ) );
    MUST( CALL( compositor6, 7, (void *, void *, IInspectable **) )( compositor6, geometry, &clip ) );
    MUST( IInspectable_QueryInterface( clip, &IID_ICompositionClip, (void **)&base ) );
    MUST( IVisual_put_Clip( visual, base ) );
    MUST( ICompositorController_Commit( controller ) );
    pump( 300 );
    corner = redness( 118, 18 );
    inside = redness( 150, 50 );
    edge = redness( 150, 5 );
    CHECK( !corner && inside > 250 && !edge, "ellipse clip: corner %d, middle %d, above it %d", corner, inside, edge );
    MUST( IVisual_put_Clip( visual, NULL ) );
    shift.X = 0.0f;
    MUST( IVisual_put_Offset( visual, shift ) );
    MUST( ICompositorController_Commit( controller ) );
    pump( 200 );
    return 0;
}

int main(void)
{
    static const TimeSpan second = {10000000};
    struct Vector3 from = {0.0f, 0.0f, 0.0f}, to = {200.0f, 0.0f, 0.0f}, offset;
    IVector3KeyFrameAnimation *vector;
    IScalarKeyFrameAnimation *scalar;
    ICompositorDesktopInterop *interop;
    ICompositionColorBrush *color_brush;
    ILinearEasingFunction *linear;
    ICompositionEasingFunction *easing;
    ICompositionAnimation *animation;
    ICompositorController *controller;
    ICompositionScopedBatch *batch;
    ICompositionObject *object;
    IDesktopWindowTarget *target;
    ICompositionTarget *composition_target;
    struct key_frame_animation_iface *frames;
    ICompositionBrush *brush;
    EventRegistrationToken token;
    IInspectable *inspectable;
    ICompositor *compositor;
    ISpriteVisual *sprite, *background;
    IVisualCollection *children;
    IContainerVisual *container;
    IVisual *visual, *root;
    struct Vector2 size = {100.0f, 100.0f};
    struct Vector2 root_size = {400.0f, 100.0f};
    Color red = {255, 255, 0, 0}, white = {255, 255, 255, 255};
    HSTRING name;
    FLOAT opacity;
    int i, value, last, distinct, backward;
    WNDCLASSW wc = {0};

    wc.lpfnWndProc = DefWindowProcW;
    wc.lpszClassName = L"composition_check";
    wc.hbrBackground = GetStockObject( WHITE_BRUSH );
    RegisterClassW( &wc );
    window = CreateWindowExW( WS_EX_TOPMOST, L"composition_check", L"", WS_POPUP | WS_VISIBLE | WS_CLIPCHILDREN,
                              50, 50, 400, 100, 0, 0, 0, NULL );
    pump( 300 );

    MUST( RoInitialize( RO_INIT_SINGLETHREADED ) );
    name = string( L"Windows.UI.Composition.Core.CompositorController" );
    MUST( RoActivateInstance( name, &inspectable ) );
    WindowsDeleteString( name );
    MUST( IInspectable_QueryInterface( inspectable, &IID_ICompositorController, (void **)&controller ) );
    MUST( ICompositorController_get_Compositor( controller, &compositor ) );
    MUST( ICompositor_QueryInterface( compositor, &IID_ICompositorDesktopInterop, (void **)&interop ) );
    MUST( ICompositorDesktopInterop_CreateDesktopWindowTarget( interop, window, TRUE, &target ) );
    MUST( IDesktopWindowTarget_QueryInterface( target, &IID_ICompositionTarget, (void **)&composition_target ) );
    MUST( ICompositor_CreateSpriteVisual( compositor, &sprite ) );
    MUST( ISpriteVisual_QueryInterface( sprite, &IID_IVisual, (void **)&visual ) );
    MUST( ISpriteVisual_QueryInterface( sprite, &IID_ICompositionObject, (void **)&object ) );
    MUST( ICompositor_CreateColorBrushWithColor( compositor, red, &color_brush ) );
    MUST( ICompositionColorBrush_QueryInterface( color_brush, &IID_ICompositionBrush, (void **)&brush ) );
    MUST( ISpriteVisual_put_Brush( sprite, brush ) );
    MUST( IVisual_put_Size( visual, size ) );

    /* An opaque white root under the square: without a compositing manager X11 cannot blend the
     * translucent pixels of a layer window with the window behind it. */
    MUST( ICompositor_CreateSpriteVisual( compositor, &background ) );
    MUST( ICompositor_CreateColorBrushWithColor( compositor, white, &color_brush ) );
    MUST( ICompositionColorBrush_QueryInterface( color_brush, &IID_ICompositionBrush, (void **)&brush ) );
    MUST( ISpriteVisual_put_Brush( background, brush ) );
    MUST( ISpriteVisual_QueryInterface( background, &IID_IVisual, (void **)&root ) );
    MUST( IVisual_put_Size( root, root_size ) );
    MUST( ISpriteVisual_QueryInterface( background, &IID_IContainerVisual, (void **)&container ) );
    MUST( IContainerVisual_get_Children( container, &children ) );
    MUST( IVisualCollection_InsertAtTop( children, visual ) );
    MUST( ICompositionTarget_put_Root( composition_target, root ) );
    MUST( ICompositorController_Commit( controller ) );
    pump( 300 );
    value = redness( 50, 50 );
    CHECK( value > 250, "the square is on screen, redness %d", value );
    if (value <= 250) return 1;

    if (shadow_and_clip( compositor, controller, sprite, visual )) return 1;

    MUST( ICompositor_CreateLinearEasingFunction( compositor, &linear ) );
    MUST( ILinearEasingFunction_QueryInterface( linear, &IID_ICompositionEasingFunction, (void **)&easing ) );

    /* Opacity 1 -> 0 in a scoped batch */
    MUST( ICompositor_CreateScopedBatch( compositor, CompositionBatchTypes_Animation, &batch ) );
    MUST( ICompositionScopedBatch_add_Completed( batch, &handler, &token ) );
    MUST( ICompositor_CreateScalarKeyFrameAnimation( compositor, &scalar ) );
    MUST( IScalarKeyFrameAnimation_QueryInterface( scalar, &key_frame_animation_iid, (void **)&frames ) );
    MUST( frames->lpVtbl->put_Duration( frames, second ) );
    MUST( IScalarKeyFrameAnimation_InsertKeyFrameWithEasingFunction( scalar, 1.0f, 0.0f, easing ) );
    MUST( IScalarKeyFrameAnimation_QueryInterface( scalar, &IID_ICompositionAnimation, (void **)&animation ) );
    name = string( L"Opacity" );
    MUST( ICompositionObject_StartAnimation( object, name, animation ) );
    MUST( ICompositionScopedBatch_End( batch ) );
    CHECK( !completed, "the batch is not completed while its animation runs" );
    MUST( ICompositorController_Commit( controller ) );
    for (i = distinct = backward = 0, last = 256; i < 10; ++i)
    {
        pump( 80 );
        value = redness( 50, 50 );
        printf( "  opacity frame %d: redness %d\n", i, value );
        if (value > last) ++backward;
        if (value != last && value > 5 && value < 250) ++distinct;
        last = value;
    }
    CHECK( distinct >= 4 && !backward, "opacity fades: %d distinct values in between", distinct );
    pump( 500 );
    value = redness( 50, 50 );
    IVisual_get_Opacity( visual, &opacity );
    CHECK( value == 0 && opacity == 0.0f, "opacity ends at 0: redness %d, value %.2f", value, opacity );
    CHECK( completed == 1, "the batch completed once after the animation (%ld)", (long)completed );

    /* Offset 0 -> 200 */
    MUST( IVisual_put_Opacity( visual, 1.0f ) );
    MUST( ICompositor_CreateVector3KeyFrameAnimation( compositor, &vector ) );
    MUST( IVector3KeyFrameAnimation_QueryInterface( vector, &key_frame_animation_iid, (void **)&frames ) );
    MUST( frames->lpVtbl->put_Duration( frames, second ) );
    MUST( IVector3KeyFrameAnimation_InsertKeyFrame( vector, 0.0f, from ) );
    MUST( IVector3KeyFrameAnimation_InsertKeyFrameWithEasingFunction( vector, 1.0f, to, easing ) );
    MUST( IVector3KeyFrameAnimation_QueryInterface( vector, &IID_ICompositionAnimation, (void **)&animation ) );
    name = string( L"Offset" );
    MUST( ICompositionObject_StartAnimation( object, name, animation ) );
    MUST( ICompositorController_Commit( controller ) );
    for (i = distinct = backward = 0, last = -1; i < 8; ++i)
    {
        pump( 80 );
        value = square_left();
        printf( "  offset frame %d: left edge %d\n", i, value );
        if (value < last) ++backward;
        if (value != last && value > 5 && value < 195) ++distinct;
        last = value;
    }
    CHECK( distinct >= 4 && !backward, "offset moves: %d distinct positions in between", distinct );
    pump( 800 );
    value = square_left();
    IVisual_get_Offset( visual, &offset );
    CHECK( value == 200 && offset.X == 200.0f, "offset ends at 200: left edge %d, value %.1f", value, offset.X );

    /* stopping keeps what is on screen */
    MUST( ICompositionObject_StartAnimation( object, name, animation ) );
    MUST( ICompositorController_Commit( controller ) );
    pump( 500 );
    MUST( ICompositionObject_StopAnimation( object, name ) );
    IVisual_get_Offset( visual, &offset );
    CHECK( offset.X > 20.0f && offset.X < 180.0f, "StopAnimation leaves the current value, %.1f", offset.X );

    printf( failures ? "%d check(s) failed\n" : "all checks passed\n", failures );
    return failures != 0;
}

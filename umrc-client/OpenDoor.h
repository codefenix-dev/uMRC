/* OpenDoors Online Software Programming Toolkit
 * (C) Copyright 1991 - 1999 by Brian Pirie.
 *
 * Oct-2001 door32.sys/socket modifications by Rob Swindell (www.synchro.net)
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with this library; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA 02110-1301 USA
 *
 *
 *        File: OpenDoor.h
 *
 * Description: C/C++ definition of the OpenDoors API. Any program source file
 *              that uses OpenDoors must #include this file.
 *
 *   Revisions: Date          Ver   Who  Change
 *              ---------------------------------------------------------------
 *              Dec 02, 1995  6.00  BP   New file header format.
 *              Dec 09, 1995  6.00  BP   Added od_multiline_edit() prototype.
 *              Dec 12, 1995  6.00  BP   Cleaned up, added DLL definitions.
 *              Dec 12, 1995  6.00  BP   Moved ODPLAT_??? to OpenDoor.h.
 *              Dec 21, 1995  6.00  BP   Add ability to use already open port.
 *              Dec 22, 1995  6.00  BP   Added od_connect_speed.
 *              Dec 23, 1995  6.00  BP   Added EDIT_FLAG_SHOW_SIZE.
 *              Dec 30, 1995  6.00  BP   Added ODCALL for calling convention.
 *              Jan 01, 1996  6.00  BP   BCC32 compatibility changes.
 *              Jan 01, 1996  6.00  BP   Added new mulitline editor options.
 *              Jan 01, 1996  6.00  BP   Added od_disable_dtr, DIS_DTR_DISABLE.
 *              Jan 03, 1996  6.00  BP   Further BCC32 compatiblity changes.
 *              Jan 04, 1996  6.00  BP   Added od_get_input() and related defs.
 *              Jan 07, 1996  6.00  BP   Added OD_GLOBAL_CONV.
 *              Jan 19, 1996  6.00  BP   Removed some unused stuff.
 *              Jan 19, 1996  6.00  BP   Added od_internal_debug.
 *              Jan 23, 1996  6.00  BP   Added od_exiting and ERR_UNSUPPORTED.
 *              Jan 30, 1996  6.00  BP   New extern "C" decl for od_control.
 *              Jan 30, 1996  6.00  BP   Replaced od_yield() with od_sleep().
 *              Jan 31, 1996  6.00  BP   Added DIS_NAME_PROMPT.
 *              Jan 31, 1996  6.00  BP   Added tODMilliSec, OD_NO_TIMEOUT.
 *              Jan 31, 1996  6.00  BP   Added timeout for od_get_input().
 *              Feb 02, 1996  6.00  BP   Add RA 2.50-related od_control vars.
 *              Feb 03, 1996  6.00  BP   Added more editor options.
 *              Feb 06, 1996  6.00  BP   Added od_silent_mode.
 *              Feb 08, 1996  6.00  BP   Added editor buffer grow option.
 *              Feb 13, 1996  6.00  BP   Added od_get_input() flags parameter.
 *              Feb 14, 1996  6.00  BP   Recognize Borland's __WIN32__ define.
 *              Feb 17, 1996  6.00  BP   Added OD_KEY_F1 thru OD_KEY_F10.
 *              Feb 19, 1996  6.00  BP   Changed version number to 6.00.
 *              Feb 27, 1996  6.00  BP   Added od_max_key_latency.
 *              Mar 03, 1996  6.10  BP   Begin version 6.10.
 *              Mar 03, 1996  6.10  BP   Fixed OD_COMPONENT for medium mem mod.
 *              Mar 06, 1996  6.10  BP   Added TRIBBS.SYS support.
 *              Mar 06, 1996  6.10  BP   Added COM_DOOR32.
 *              Mar 11, 1996  6.10  BP   Added OD_VERSION.
 *              Mar 13, 1996  6.10  BP   Added od_get_cursor().
 *              Mar 13, 1996  6.10  BP   Added od_local_win_col.
 *              Mar 14, 1996  6.10  BP   Added od_config_callback.
 *              Mar 21, 1996  6.10  BP   Added od_control_get().
 *              Apr 08, 1996  6.10  BP   Added command-line parsing callbacks.
 *              Oct 19, 2001  6.20  RS   Added door32.sys and socket support.
 *              Oct 19, 2001  6.21  RS   Fixed socket disconnect bug.
 */

/* Only parse OpenDoor.h once. */
#ifndef _INC_OPENDOOR
#define _INC_OPENDOOR

#include <stddef.h>

/* ========================================================================= */
/* Version and platform definitions.                                         */
/* ========================================================================= */

/* OpenDoors API version number. */
#define OD_VERSION 0x650

#define DIRSEP		'\\'
#define DIRSEP_STR	"\\"

/* OpenDoors target platform. */
#if defined(WIN32) || defined(__WIN32__) || defined(_WIN32)
# define ODPLAT_WIN32
# undef ODPLAT_DOS
# ifdef OD_WIN32_STATIC
# else /* !OD_WIN32_STATIC */
#  define OD_DLL
# endif /* !OD_WIN32_STATIC */
#else /* !WIN32 */
# if defined(__unix__) || defined(__NetBSD__) || defined(__APPLE__)
#  define ODPLAT_NIX
#  undef ODPLAT_DOS
#  undef DIRSEP
#  define DIRSEP '/'
#  undef DIRSEP_STR
#  define DIRSEP_STR "/"
# else
#  if defined(__WATCOMC__) && defined(__386__)
#   define ODPLAT_DOS32
#   undef ODPLAT_DOS
#   undef ODPLAT_WIN32
#  else
#   define ODPLAT_DOS
#   undef ODPLAT_DOS32
#   undef ODPLAT_WIN32
#  endif
# endif /* !NIX */
#endif /* !WIN32 */

#ifdef ODPLAT_DOS32
# ifndef __WATCOMC__
#  error ODPLAT_DOS32 requires Open Watcom
# endif
# ifndef __386__
#  error ODPLAT_DOS32 requires the Open Watcom 32-bit compiler
# endif
# ifndef __FLAT__
#  error ODPLAT_DOS32 requires the flat memory model
# endif
# ifdef __SW_RI
#  error ODPLAT_DOS32 does not support the -ri return convention
# endif
#endif


/* Include any other headers required by OpenDoor.h. */
#ifdef ODPLAT_WIN32 
#include "ws2tcpip.h"
#include "windows.h"
#endif /* ODPLAT_WIN32 */

/* For DLL versions, definitions of function or data that is exported from */
/* a module or imported into a module.                                     */
#ifdef OD_DLL
# if defined(BUILDING_OPENDOORS) && defined(OPENDOORS_USE_DEF_EXPORTS)
#  define OD_EXPORT
# elif defined(_MSC_VER) || defined(__BORLANDC__) || defined(__MINGW32__)
#  define OD_EXPORT __declspec(dllexport)
# else /* !_MSC_VER || __BORLANDC__ */
#  define OD_EXPORT _export
# endif /* !_MSC_VER */
# define OD_IMPORT DECLSPEC_IMPORT
#else /* !OD_DLL */
# if defined(BUILDING_OPENDOORS) && (__GNUC__ >= 4)
#  define OD_EXPORT __attribute__ ((visibility ("default")))
#  define OD_IMPORT __attribute__ ((visibility ("hidden")))
# else
#  define OD_EXPORT
#  define OD_IMPORT
# endif
#endif /* !OD_DLL */

/* Definition of function naming convention used by OpenDoors. */
#ifdef __cplusplus
# define OD_NAMING_CONVENTION extern "C"
#else /* !__cplusplus */
# define OD_NAMING_CONVENTION
#endif /* !__cplusplus */

/* Definition of function calling convention used by OpenDoors. */
#ifdef ODPLAT_WIN32
#define ODCALL WINAPI
#define ODVCALL WINAPIV
#define OD_GLOBAL_CONV WINAPI
#else
# ifdef ODPLAT_DOS32
# ifdef __SW_3S
#  define ODCALL __cdecl
#  define OD_GLOBAL_CONV __cdecl
# else
#  define ODCALL __watcall
#  define OD_GLOBAL_CONV __watcall
# endif
#define ODVCALL __cdecl
# else /* !ODPLAT_DOS32 */
#define ODCALL
#define ODVCALL
#define OD_GLOBAL_CONV
# endif /* !ODPLAT_DOS32 */
#endif /* !ODPLAT_WIN32 */

/* Door callbacks and built-ins share one calling convention. */
#ifdef ODPLAT_WIN32
#define ODCALLBACK __cdecl
#else
#define ODCALLBACK ODCALL
#endif

/* OpenDoors API function declaration type. */
#ifdef BUILDING_OPENDOORS
# define ODAPIDEF OD_NAMING_CONVENTION OD_EXPORT
#else /* !BUILDING_OPENDOORS */
# define ODAPIDEF OD_NAMING_CONVENTION OD_IMPORT
#endif /* !BUILDING_OPENDOORS */

/* OpenDoors API global variable definition and declaration types. */
#define OD_API_VAR_DEFN OD_NAMING_CONVENTION OD_EXPORT

#ifdef BUILDING_OPENDOORS
#define OD_API_VAR_DECL extern OD_EXPORT
#else /* !BUILDING_OPENDOORS */
#define OD_API_VAR_DECL extern OD_IMPORT
#endif /* !BUILDING_OPENDOORS */

/* Explicitly far pointers. */
#ifdef ODPLAT_DOS
#define ODFAR far
#else /* !ODPLAT_DOS */
#define ODFAR
#endif /* !ODPLAT_DOS */


/* ========================================================================= */
/* Primitive data types.                                                     */
/* ========================================================================= */

/* Unix ABIs use the same fixed-width types, even in C89 and C++98. */
#if defined(ODPLAT_NIX) || (__STDC_VERSION__ >= 199901L) || (__cplusplus >= 201103L)
#include <stdint.h>
#endif

/* Portable types that are the same size across all platforms */
#ifndef ODPLAT_WIN32
# if defined(ODPLAT_NIX) || (__STDC_VERSION__ >= 199901L) || (__cplusplus >= 201103L)
   typedef uint8_t            BYTE;                        /* Unsigned, 8 bits. */
   typedef uint16_t           WORD;                       /* Unsigned, 16 bits. */
   typedef uint32_t           DWORD;                      /* Unsigned, 32 bits. */
   typedef uintptr_t          DWORD_PTR;
# else
#  ifndef BYTE
    typedef unsigned char      BYTE;                        /* Unsigned, 8 bits. */
#  endif
#  ifndef WORD
    typedef unsigned short     WORD;                       /* Unsigned, 16 bits. */
#  endif
#  ifndef DWORD
#   if defined(__LP64__)
    typedef unsigned int       DWORD;
#   else
    typedef unsigned long      DWORD;                      /* Unsigned, 32 bits. */
#   endif
#  endif
#  ifndef DWORD_PTR
/* Covers both near and far DOS pointers. Checked below. */
    typedef unsigned long      DWORD_PTR; /* Unsigned, big enough for a pointer. */
#  endif
# endif
/* Retain the legacy spelling in pre-C99 and pre-C++11 source. */
# if !defined(CHAR) && (__STDC_VERSION__ < 199901L) && (__cplusplus < 201103L)
   typedef char               CHAR;
# endif
# define DWORD_DEFINED
# define WORD_DEFINED
#endif /* !ODPLAT_WIN32 */

#if defined(ODPLAT_NIX) || (__STDC_VERSION__ >= 199901L) || (__cplusplus >= 201103L)
typedef int8_t             INT8;                          /* Signed, 8 bits. */
typedef int16_t            INT16;                        /* Signed, 16 bits. */
#ifndef ODPLAT_WIN32	/* avoid type redefinition from basetsd.h */
typedef int32_t            INT32;                        /* Signed, 32 bits. */
#endif
#else
typedef signed char        INT8;                          /* Signed, 8 bits. */
typedef signed short int   INT16;                        /* Signed, 16 bits. */
#ifndef ODPLAT_WIN32	/* avoid type redefinition from basetsd.h */
# if defined(__LP64__)
typedef signed int         INT32;
# else
typedef signed long int    INT32;                        /* Signed, 32 bits. */
# endif
#endif
#endif


/* Types that vary in size depending on platform. These are guaranteed to be */
/* at least the given size, but may be larger if this platform can          */
/* represent a larger value more efficiently (or as efficiently).           */
#ifndef ODPLAT_WIN32
typedef int                INT;                /* Integer, at least 16 bits. */
typedef unsigned int       UINT;      /* Unsigned integer, at least 16 bits. */
#ifndef BOOL
typedef char               BOOL;           /* Boolean value, at least 1 bit. */
#endif /* !BOOL */
#endif /* !ODPLAT_WIN32 */

/* TRUE and FALSE manifest constants, for use with BOOL data type. */
#ifndef FALSE
#define FALSE 0
#endif /* !FALSE */
#ifndef TRUE
#define TRUE 1
#endif /* !TRUE */


/* ========================================================================= */
/* OpenDoors complex data types and defines.                                 */
/* ========================================================================= */

/* Use C89-compatible checks so an incompatible consumer fails at compile time. */
typedef char od_check_integer_widths[
   sizeof(BYTE) == 1 && sizeof(WORD) == 2 && sizeof(DWORD) == 4 &&
   sizeof(INT8) == 1 && sizeof(INT16) == 2 && sizeof(INT32) == 4 &&
   sizeof(DWORD_PTR) >= sizeof(void *) ? 1 : -1];
#ifdef ODPLAT_WIN32
typedef char od_check_bool_width[sizeof(BOOL) == 4 ? 1 : -1];
#else
typedef char od_check_bool_width[sizeof(BOOL) == 1 ? 1 : -1];
#endif

/* Millisecond time type. */
typedef DWORD tODMilliSec;

/* Isolate public records from packing active at the inclusion site. */
#if defined(__WATCOMC__)
# if defined(ODPLAT_DOS)
#pragma pack( __push, 2 )
# else
#pragma pack( __push, 8 )
# endif
# ifdef ODPLAT_WIN32
#pragma enum int
# else
#pragma enum minimum
# endif
#elif defined(ODPLAT_NIX) || defined(ODPLAT_WIN32)
#pragma pack(push, 8)
#endif

/* Local bitmap mode and input. */
typedef struct ODBitmap tODBitmap;

typedef enum
{
   OD_BITMAP_UNAVAILABLE = -2,
   OD_BITMAP_ERROR = -1,
   OD_BITMAP_TIMEOUT = 0,
   OD_BITMAP_OK = 1
} tODBitmapResult;

typedef enum
{
   OD_BITMAP_INDEX8 = 1
} tODBitmapPixelFormat;

typedef struct
{
   unsigned width, height;
   /* Set both aspect dimensions to zero for the logical raster aspect. */
   unsigned aspect_width, aspect_height;
   tODBitmapPixelFormat pixel_format;
   unsigned palette_size;
} tODBitmapMode;

typedef struct
{
   BYTE red, green, blue;
} tODBitmapColor;

typedef struct
{
   const BYTE *pixels;
   DWORD length, stride; /* Byte count and byte distance between rows. */
   const tODBitmapColor *palette; /* One entry per color in the mode. */
} tODBitmapFrame;

typedef enum
{
   OD_BITMAP_CHARACTER,
   OD_BITMAP_EXTENDED_KEY,
   OD_BITMAP_MOUSE_MOVE,
   OD_BITMAP_MOUSE_BUTTON,
   OD_BITMAP_MOUSE_WHEEL,
   OD_BITMAP_CLOSE
} tODBitmapEventType;

#define OD_BITMAP_MOUSE_LEFT   0x01
#define OD_BITMAP_MOUSE_MIDDLE 0x02
#define OD_BITMAP_MOUSE_RIGHT  0x04
#define OD_BITMAP_MOUSE_X1     0x08
#define OD_BITMAP_MOUSE_X2     0x10

typedef struct
{
   tODBitmapEventType type;
   union
   {
      BYTE key;
      struct
      {
         INT32 x, y; /* Logical pixels, or -1 outside the image. */
         INT32 wheel_x, wheel_y;
         unsigned buttons;
      } mouse;
   } data;
} tODBitmapEvent;

/* Counted remote output result. */
typedef enum
{
   OD_SEND_ERROR = -1,
   OD_SEND_TIMEOUT = 0,
   OD_SEND_OK = 1
} tODSendResult;

/* Named filesystem reservation result. */
typedef enum
{
   OD_RESERVE_ERROR = -1,
   OD_RESERVE_PENDING = 0,
   OD_RESERVE_ACQUIRED = 1
} tODReserveResult;

/* A successful acquisition owns one reference until od_unlock_file(). */
typedef struct ODFileLock tODFileLock;
#ifdef ODPLAT_WIN32
typedef wchar_t tODPathChar;
#else
typedef char tODPathChar;
#endif
typedef struct
{
   const char *operation;
   DWORD code;
} tODLockError;

#define OD_CANVAS_AVAILABLE       16
#define OD_CANVAS_BMP_ONLY        32
#define OD_CANVAS_REMOTE   1
#define OD_CANVAS_UTF8     2
#define OD_CANVAS_INDEXED  4
#define OD_CANVAS_WIDE     8

#define OD_LOCK_PORTABLE          0
#define OD_LOCK_NATIVE            1


#define OD_DROP_DETECT            0
#define OD_DROP_ALLOW_BLANK_ACCOUNT 0x100
#define OD_DROP_READ              1
#define OD_DROP_SEARCH            2
#define OD_DROP_OK                0
#define OD_DROP_MISSING           1
#define OD_DROP_AMBIGUOUS         2
#define OD_DROP_MISMATCH          3
#define OD_DROP_INVALID           4
#define OD_DROP_IO                5

#define OD_WRITEBACK_OK           0
#define OD_WRITEBACK_STALE        1
#define OD_WRITEBACK_IO           2

/* Read-only view of an inspected drop file, owned until od_free_dropfile().
 * All strings are non-NULL. Numeric fields retain the source spelling. */
typedef struct {
   INT format;
   BOOL utf8;
   const char *path, *name, *alias, *id, *number, *node, *connection, *endpoint;
} tODCaller;

/* Borrowed fields from an inspected file. NULL or -1 means absent.
 * Text retains the original field spelling and the caller's file encoding. */
typedef struct {
   const char *minutes, *seconds, *deadline, *baud, *locked_baud, *port;
   const char *security, *columns, *rows, *bbs_name, *location;
   INT ansi, avatar, rip, local_display;
} tODDropSource;

#define OD_TRANSPORT_UNKNOWN      0
#define OD_TRANSPORT_LOCAL        1
#define OD_TRANSPORT_STDIO        2
#define OD_TRANSPORT_SERIAL       3
#define OD_TRANSPORT_WINSERIAL    4
#define OD_TRANSPORT_SOCKET       5
#define OD_TRANSPORT_TELNET       6
#define OD_TRANSPORT_HANDLE       7
#define OD_TRANSPORT_UART         8
#define OD_TRANSPORT_FOSSIL       9

/* Original transport before overrides. Handle and baud can both be zero. */
typedef struct {
   INT method;
   BOOL has_handle, has_baud;
   DWORD_PTR handle;
   DWORD baud;
} tODTransport;

/* Special value tODMilliSec value for no timeouts. */
#ifdef ODPLAT_WIN32
#define OD_NO_TIMEOUT INFINITE
#else /* !ODPLAT_WIN32 */
#define OD_NO_TIMEOUT 0xffffffffL
#endif /* !ODPLAT_WIN32 */


/* Multi-line editor defintions. */

#ifdef ODPLAT_DOS32
#pragma enum pop
#pragma enum int
#endif

/* Editor text formats. */
typedef enum
{
    FORMAT_PARAGRAPH_BREAKS
   ,FORMAT_LINE_BREAKS
   ,FORMAT_FTSC_MESSAGE
   ,FORMAT_NO_WORDWRAP
} tODEditTextFormat;

/* Menu callback function return values. */
typedef enum
{
    EDIT_MENU_DO_NOTHING
   ,EDIT_MENU_EXIT_EDITOR
} tODEditMenuResult;

/* Editor flags. */
#define EFLAG_NORMAL       0x00000000
#define EFLAG_CP437        0x00000001

/* Optional multi-line editor settings. */
typedef struct
{
   INT nAreaLeft;
   INT nAreaTop;
   INT nAreaRight;
   INT nAreaBottom;
   tODEditTextFormat TextFormat;
   tODEditMenuResult (ODCALLBACK *pfMenuCallback)(void *pUnused);
   void * (ODCALLBACK *pfBufferRealloc)(void *pOriginalBuffer,
      UINT unNewSize);
   DWORD dwEditFlags;
   char *pszFinalBuffer;
   UINT unFinalBufferSize;
} tODEditOptions;

/* Editor return values. */
#define OD_MULTIEDIT_ERROR          0
#define OD_MULTIEDIT_SUCCESS        1


/* Input event information. */

/* Input event types. */
typedef enum
{
    EVENT_CHARACTER
   ,EVENT_EXTENDED_KEY
} tODInputEventType;

/* Extended key codes. */
#define OD_KEY_F1          0x3b
#define OD_KEY_F2          0x3c
#define OD_KEY_F3          0x3d
#define OD_KEY_F4          0x3e
#define OD_KEY_F5          0x3f
#define OD_KEY_F6          0x40
#define OD_KEY_F7          0x41
#define OD_KEY_F8          0x42
#define OD_KEY_F9          0x43
#define OD_KEY_F10         0x44
#define OD_KEY_UP          0x48
#define OD_KEY_DOWN        0x50
#define OD_KEY_LEFT        0x4b
#define OD_KEY_RIGHT       0x4d
#define OD_KEY_INSERT      0x52
#define OD_KEY_DELETE      0x53
#define OD_KEY_HOME        0x47
#define OD_KEY_END         0x4f
#define OD_KEY_PGUP        0x49
#define OD_KEY_PGDN        0x51
#define OD_KEY_F11         0x85
#define OD_KEY_F12         0x86
#define OD_KEY_SHIFTTAB    0x0f

/* Set when a Unicode replacement was synthesized for malformed input. */
#define OD_INPUT_MALFORMED 0x01

/* Input event structure. */
typedef struct
{
   tODInputEventType EventType;
   BOOL bFromRemote;
   char chKeyPress;
   BYTE btFlags;
   DWORD dwCodePoint;
} tODInputEvent;

/* Options for the prompt readers. Start with a zeroed record. */
#define OD_READ_ECHO          0x01
#define OD_READ_NEWLINE       0x02
#define OD_READ_NO_EDIT       0x04
#define OD_READ_UTF8          0x08
#define OD_READ_DEADLINE      0x10
#define OD_READ_DEFAULT       0x20
#define OD_READ_LOCAL_CR      0x40
#define OD_READ_REMOTE_CR     0x80

#define OD_READ_DISCARD           0x0100
#define OD_READ_CONTROLS          0x0200

#define OD_READ_CP437_ONLY        0x1000

#define OD_PAUSE_INLINE           0x0400
#define OD_PAUSE_ATTRIBUTE        0x0800

#define OD_READ_ERROR         0
#define OD_READ_OK            1
#define OD_READ_TIMEOUT       2
#define OD_READ_CANCELLED     3
#define OD_READ_INVALID       4
#define OD_READ_PAGE              5

typedef struct
{
   WORD flags;
   BYTE mask;
   DWORD cancel; /* Unicode scalar, zero disables cancellation */
   DWORD seconds;
   WORD milliseconds;
   INT32 default_value;
} tODReadOptions;

/* Source of each dimension reported by od_get_geometry(). */
#define OD_SIZE_DEFAULT  0
#define OD_SIZE_SUPPLIED 1
#define OD_SIZE_DETECTED 2

#if defined(__WATCOMC__)
#pragma enum pop
#pragma pack( __pop )
#elif defined(ODPLAT_NIX) || defined(ODPLAT_WIN32)
#pragma pack(pop)
/* A short enum changes both the event layout and result types. */
typedef char od_check_enum_widths[
   sizeof(tODBitmapResult) == 4 && sizeof(tODBitmapPixelFormat) == 4 &&
   sizeof(tODBitmapEventType) == 4 && sizeof(tODSendResult) == 4 &&
   sizeof(tODReserveResult) == 4 && sizeof(tODEditTextFormat) == 4 &&
   sizeof(tODEditMenuResult) == 4 && sizeof(tODInputEventType) == 4 ? 1 : -1];
#endif


/* Third option (in addition to TRUE and FALSE) for tri-state options. */
#define MAYBE 2

/* od_spawnvpe() flags. */
#if defined(ODPLAT_WIN32) || defined(ODPLAT_DOS32)
#include <process.h>
#else
#define P_WAIT                  0
#define P_NOWAIT                1
#endif
#define CURRENT                 0
#define IRET                    1

/* od_edit_str() flags. */
#define EDIT_FLAG_NORMAL        0x0000
#define EDIT_FLAG_NO_REDRAW     0x0001
#define EDIT_FLAG_FIELD_MODE    0x0002
#define EDIT_FLAG_EDIT_STRING   0x0004
#define EDIT_FLAG_STRICT_INPUT  0x0008
#define EDIT_FLAG_PASSWORD_MODE 0x0010
#define EDIT_FLAG_ALLOW_CANCEL  0x0020
#define EDIT_FLAG_FILL_STRING   0x0040
#define EDIT_FLAG_AUTO_ENTER    0x0080
#define EDIT_FLAG_AUTO_DELETE   0x0100
#define EDIT_FLAG_KEEP_BLANK    0x0200
#define EDIT_FLAG_PERMALITERAL  0x0400
#define EDIT_FLAG_LEAVE_BLANK   0x0800
#define EDIT_FLAG_SHOW_SIZE     0x1000
#define EDIT_FLAG_CP437         0x2000
#define EDIT_FLAG_UNRESTRICTED  0x4000

/* od_edit_str() return values. */
#define EDIT_RETURN_ERROR       0
#define EDIT_RETURN_CANCEL      1
#define EDIT_RETURN_ACCEPT      2
#define EDIT_RETURN_PREVIOUS    3
#define EDIT_RETURN_NEXT        4

/* od_popup_menu() flag values. */
#define MENU_NORMAL             0x0000
#define MENU_ALLOW_CANCEL       0x0001
#define MENU_PULLDOWN           0x0002
#define MENU_KEEP               0x0004
#define MENU_DESTROY            0x0008

/* od_autodetect() flag values. */
#define DETECT_NORMAL           0x0000

/* od_scroll() flags. */
#define SCROLL_NORMAL           0x0000
#define SCROLL_NO_CLEAR         0x0001

/* OpenDoors status line settings */
#define STATUS_NORMAL           0
#define STATUS_NONE             8
#define STATUS_ALTERNATE_1      1
#define STATUS_ALTERNATE_2      2
#define STATUS_ALTERNATE_3      3
#define STATUS_ALTERNATE_4      4
#define STATUS_ALTERNATE_5      5
#define STATUS_ALTERNATE_6      6
#define STATUS_ALTERNATE_7      7

/* OpenDoors color definitions. */
#define D_BLACK                 0
#define D_BLUE                  1
#define D_GREEN                 2
#define D_CYAN                  3
#define D_RED                   4
#define D_MAGENTA               5
#define D_BROWN                 6
#define D_GREY                  7
#define L_BLACK                 8
#define L_BLUE                  9
#define L_GREEN                 10
#define L_CYAN                  11
#define L_RED                   12
#define L_MAGENTA               13
#define L_YELLOW                14
#define L_WHITE                 15
#define B_BLACK                 L_BLACK
#define B_BLUE                  L_BLUE
#define B_GREEN                 L_GREEN
#define B_CYAN                  L_CYAN
#define B_RED                   L_RED
#define B_MAGENTA               L_MAGENTA
#define B_BROWN                 L_YELLOW
#define B_GREY                  L_WHITE

/* Door information file formats (od_control.od_info_type). */
#define DORINFO1              0                              /* DORINFO?.DEF */
#define EXITINFO              1     /* QBBS 2.6? EXITINFO.BBS & DORINFO?.DEF */
#define RA1EXITINFO           2       /* RA 1.?? EXITINFO.BBS & DORINFO?.DEF */
#define CHAINTXT              3                                 /* CHAIN.TXT */
#define SFDOORSDAT            4                               /* SFDOORS.DAT */
#define CALLINFO              5                              /* CALLINFO.BBS */
#define DOORSYS_GAP           6                     /* GAP/PC-Board DOOR.SYS */
#define DOORSYS_DRWY          7                          /* DoorWay DOOR.SYS */
#define QBBS275EXITINFO       8               /* QuickBBS 2.75+ EXITINFO.BBS */
#define CUSTOM                9                /* User-defined custom format */
#define DOORSYS_WILDCAT       10                        /* WildCat! DOOR.SYS */
#define RA2EXITINFO           11                    /* RA 2.00+ EXITINFO.BBS */
#define TRIBBSSYS             12                               /* TRIBBS.SYS */
#define DOOR32SYS             13                               /* DOOR32.SYS */
#define BBSDEVDRP             14                               /* BBSDEV.DRP */
#define DOORDROPINI           15                            /* DOORDROP.INI */
#define NO_DOOR_FILE          100      /* No door information file was found */

/* Error type (od_control.od_error). */
#define ERR_NONE              0                              /* No error yet */
#define ERR_MEMORY            1          /* Unable to allocate enough memory */
#define ERR_NOGRAPHICS        2    /* Function requires ANSI/AVATAR/RIP mode */
#define ERR_PARAMETER         3    /* Invalid value was passed to a function */
#define ERR_FILEOPEN          4                       /* Unable to open file */
#define ERR_LIMIT             5       /* An internal limit has been exceeded */
#define ERR_FILEREAD          6                  /* Unable to read from file */
#define ERR_NOREMOTE          7  /* Function may not be called in local mode */
#define ERR_GENERALFAILURE    8       /* Percise cause of failure is unknown */
#define ERR_NOTHINGWAITING    9    /* A request for data when none was ready */
#define ERR_NOMATCH           10                       /* No match was found */
#define ERR_UNSUPPORTED       11            /* Not supported in this version */

/* The shutdown cause is independent of configurable process errorlevels. */
#define OD_EXIT_EXPLICIT       0
#define OD_EXIT_CARRIER_LOST   1
#define OD_EXIT_HANGUP         2
#define OD_EXIT_TIME_EXPIRED   3
#define OD_EXIT_INACTIVITY     4
#define OD_EXIT_RETURN_TO_BBS  5
#define OD_EXIT_DOOR_LIMIT     6

/* Limiting source returned by od_get_time_budget(). */
#define OD_TIME_ERROR             (-1)
#define OD_TIME_UNLIMITED         0
#define OD_TIME_BBS               1
#define OD_TIME_STARTUP           2
#define OD_TIME_HOST              3
#define OD_TIME_DOOR              4


/* od_control.od_errorlevel indices. */
#define ERRORLEVEL_ENABLE     0
#define ERRORLEVEL_CRITICAL   1
#define ERRORLEVEL_NOCARRIER  2
#define ERRORLEVEL_HANGUP     3
#define ERRORLEVEL_TIMEOUT    4
#define ERRORLEVEL_INACTIVITY 5
#define ERRORLEVEL_DROPTOBBS  6
#define ERRORLEVEL_NORMAL     7

/* Special od_popup_menu() return values. */
#define POPUP_ERROR           -1
#define POPUP_ESCAPE          0
#define POPUP_LEFT            -2
#define POPUP_RIGHT           -3

/* od_get_input() flags. */
#define GETIN_NORMAL          0x0000
#define GETIN_RAW             0x0001
#define GETIN_RAWCTRL         0x0002
#define GETIN_UTF8            0x0004  /* Keep encoded bytes, translate keys. */
#define GETIN_UNICODE         0x0008  /* Keep characters outside CP437. */

/* od_control.od_box_chars array indicies. */
#define BOX_UPPERLEFT         0
#define BOX_TOP               1
#define BOX_UPPERRIGHT        2
#define BOX_LEFT              3
#define BOX_LOWERLEFT         4
#define BOX_LOWERRIGHT        5
#define BOX_BOTTOM            6
#define BOX_RIGHT             7

/* od_control.od_okaytopage settings. */
#define PAGE_DISABLE          0
#define PAGE_ENABLE           1
#define PAGE_USE_HOURS        2

/*  Method used for serial I/O (od_control.od_com_method). */
#define COM_FOSSIL            1
#define COM_INTERNAL          2
#define COM_WIN32             3
#define COM_DOOR32            4
#define COM_SOCKET				5
#define COM_STDIO			  6

/* Flow control method (od_control.od_com_flow_control). */
#define COM_DEFAULT_FLOW      0
#define COM_RTSCTS_FLOW       1
#define COM_NO_FLOW           2

/* Optional component initialization functions. */
ODAPIDEF void ODCALLBACK ODConfigInit(void);
ODAPIDEF void ODCALLBACK ODLogEnable(void);
ODAPIDEF void ODCALLBACK ODMPSEnable(void);

/* Optional OpenDoors component settings. */
#if defined(ODPLAT_DOS32) || defined(ODPLAT_WIN32)
typedef void ODCALLBACK OD_COMPONENT(void);
#else
# if defined(__TURBOC__) && (defined(__MEDIUM__) || defined(__LARGE__) \
    || defined(__HUGE__))
typedef void OD_COMPONENT(void);
# else
typedef void(ODFAR OD_COMPONENT)(void);
# endif
#endif
#define INCLUDE_CONFIG_FILE   (OD_COMPONENT *)ODConfigInit
#define NO_CONFIG_FILE        NULL
#define INCLUDE_LOGFILE       (OD_COMPONENT *)ODLogEnable
#define NO_LOGFILE            NULL
#define INCLUDE_MPS           (OD_COMPONENT *)ODMPSEnable
#define NO_MPS                NULL

/* Built-in personality definition functions. */
ODAPIDEF void ODCALLBACK pdef_opendoors(BYTE btOperation);
ODAPIDEF void ODCALLBACK pdef_od_onerow(BYTE btOperation);
ODAPIDEF void ODCALLBACK pdef_pcboard(BYTE btOperation);
ODAPIDEF void ODCALLBACK pdef_ra(BYTE btOperation);
ODAPIDEF void ODCALLBACK pdef_wildcat(BYTE btOperation);

/* Personality proc type. */
#if defined(ODPLAT_DOS32) || defined(ODPLAT_WIN32)
typedef void ODCALLBACK OD_PERSONALITY_PROC(BYTE);
#else
# if defined(__TURBOC__) && (defined(__MEDIUM__) || defined(__LARGE__) \
    || defined(__HUGE__))
typedef void OD_PERSONALITY_PROC(BYTE);
# else
typedef void(ODFAR OD_PERSONALITY_PROC)(BYTE);
# endif
#endif

/* Personality identifiers. */
#define PER_OPENDOORS         (OD_PERSONALITY_PROC *)pdef_opendoors
#define PER_OD_ONEROW         (OD_PERSONALITY_PROC *)pdef_od_onerow
#define PER_PCBOARD           (OD_PERSONALITY_PROC *)pdef_pcboard
#define PER_RA                (OD_PERSONALITY_PROC *)pdef_ra
#define PER_WILDCAT           (OD_PERSONALITY_PROC *)pdef_wildcat

/* od_control.od_disable flags. */
#define DIS_INFOFILE          0x0001
#define DIS_CARRIERDETECT     0x0002
#define DIS_TIMEOUT           0x0004
#define DIS_LOCAL_OVERRIDE    0x0008
#define DIS_BPS_SETTING       0x0010
#define DIS_LOCAL_INPUT       0x0020
#define DIS_SYSOP_KEYS        0x0040
#define DIS_DTR_DISABLE       0x0080
#define DIS_NAME_PROMPT       0x0100
#define DIS_SIGHUP            0x0200  /* Unix: host manages SIGHUP from startup */

#define DIS_WILDCAT               0x0400
#define DIS_WRITEBACK             0x0800
#define DIS_RIP_CLEAR             0x1000
#define DIS_REMOTE_STDIO          0x2000
#define OD_EOF_DISCONNECT         0x4000  /* od_disable policy bit */

/* Fields captured by od_set_overrides() before initialization. */
#define OD_OVERRIDE_USERNAME       0x0001
#define OD_OVERRIDE_LOCATION       0x0002
#define OD_OVERRIDE_BBSNAME        0x0004
#define OD_OVERRIDE_SECURITY       0x0008
#define OD_OVERRIDE_GRAPHICS       0x0010
#define OD_OVERRIDE_TIMELEFT       0x0020
#define OD_OVERRIDE_NODE           0x0040
#define OD_OVERRIDE_TIME           0x0080
#define OD_OVERRIDE_SILENT         0x0100
#define OD_OVERRIDE_ENCODING       0x0200
#define OD_OVERRIDE_CONNECTION     0x0400
#define OD_OVERRIDE_DROP           0x0800
#define OD_OVERRIDE_LOCAL          0x1000
#define OD_OVERRIDE_COLUMNS        0x2000
#define OD_OVERRIDE_ROWS           0x4000

/* Event status settings. */
#define ES_DELETED            0
#define ES_ENABLED            1
#define ES_DISABLED           2

/* Personality proceedure operations. */
#define PEROP_DISPLAY1        0
#define PEROP_DISPLAY2        1
#define PEROP_DISPLAY3        2
#define PEROP_DISPLAY4        3
#define PEROP_DISPLAY5        4
#define PEROP_DISPLAY6        5
#define PEROP_DISPLAY7        6
#define PEROP_DISPLAY8        7
#define PEROP_UPDATE1         10
#define PEROP_UPDATE2         11
#define PEROP_UPDATE3         12
#define PEROP_UPDATE4         13
#define PEROP_UPDATE5         14
#define PEROP_UPDATE6         15
#define PEROP_UPDATE7         16
#define PEROP_UPDATE8         17
#define PEROP_INITIALIZE      20
#define PEROP_CUSTOMKEY       21
#define PEROP_DEINITIALIZE    22


/* ========================================================================= */
/* The OpenDoors control structure (od_control)                              */
/* ========================================================================= */

/* Force byte alignment, if possible */
#if defined(__TURBOC__) && !defined(ODPLAT_WIN32)
#if(__TURBOC__ >= 0x295)
#pragma option -a-
#endif /* __TURBOC__ >= 0x295 */
#endif /* __TURBOC__ */
#if defined(ODPLAT_NIX)
#pragma pack(push, 8)
#elif defined(ODPLAT_WIN32) && !defined(__WATCOMC__)
#pragma pack(push, 1)
#elif defined(ODPLAT_DOS) && defined(_MSC_VER)
#pragma pack(1)
#elif defined(ODPLAT_WIN32) || defined(ODPLAT_DOS32) || \
   (defined(ODPLAT_DOS) && defined(__WATCOMC__))
#pragma pack( __push, 1 )
#endif

typedef struct
{
   /* Location or name of door information file (if one is to be used). */
   char          info_path[60];

   /* Serial port settings. */
   DWORD         baud;
   DWORD         od_connect_speed;
   INT16         od_com_address;
   BYTE          od_com_irq;
   BYTE          od_com_method;
   BYTE          od_com_flow_control;
   WORD          od_com_rx_buf;
   WORD          od_com_tx_buf;
   BYTE          od_com_fifo_trigger;
   BOOL          od_com_no_fifo;
   BOOL          od_no_fossil;
   BOOL          od_use_socket;
   INT16         port;
   DWORD_PTR     od_open_handle;
   BOOL          od_cp437_to_utf8_out;

   /* Caller and system information. */
   char          system_name[40];
   char          sysop_name[40];
   INT32         system_calls;
   char          system_last_caller[36];
   char          timelog_start_date[9];
   INT16         timelog_busyperhour[24];
   INT16         timelog_busyperday[7];

   char          user_name[36];
   char          user_location[26];
   char          user_password[16];
   char          user_dataphone[16];
   char          user_homephone[16];
   char          user_lasttime[6];
   char          user_lastdate[9];
   BYTE          user_attribute;
   BYTE          user_flags[4];
   DWORD         user_net_credit;
   DWORD         user_pending;
   WORD          user_messages;
   DWORD         user_lastread;
   WORD          user_security;
   DWORD         user_numcalls;
   DWORD         user_uploads;
   DWORD         user_downloads;
   DWORD         user_upk;
   DWORD         user_downk;
   DWORD         user_todayk;
   WORD          user_time_used;
   WORD          user_screen_length;
   BYTE          user_last_pwdchange;
   BYTE          user_attrib2;
   WORD          user_group;

   BYTE          event_status;
   char          event_starttime[6];
   BYTE          event_errorlevel;
   BYTE          event_days;
   BYTE          event_force;
   char          event_last_run[9];

   BYTE          user_netmailentered;
   BYTE          user_echomailentered;
   char          user_logintime[6];
   char          user_logindate[9];
   INT16         user_timelimit;
   INT32         user_loginsec;
   DWORD         user_account_credit;
   WORD          user_num;
   INT16         user_readthru;
   INT16         user_numpages;
   INT16         user_downlimit;
   char          user_timeofcreation[6];
   char          user_logonpassword[16];
   BYTE          user_wantchat;
   BYTE          user_ansi;
   INT16         user_deducted_time;
   char          user_menustack[50][9];
   BYTE          user_menustackpointer;
   char          user_handle[36];
   char          user_comment[81];
   char          user_firstcall[9];
   BYTE          user_combinedrecord[200];
   char          user_birthday[9];
   char          user_subdate[9];
   WORD          user_screenwidth;
   BYTE          user_language;
   BYTE          user_date_format;
   char          user_forward_to[36];
   BYTE          user_error_free;
   BYTE          sysop_next;
   BYTE          user_emsi_session;
   char          user_emsi_crtdef[41];
   char          user_emsi_protocols[41];
   char          user_emsi_capabilities[41];
   char          user_emsi_requests[41];
   char          user_emsi_software[41];
   BYTE          user_hold_attr1;
   BYTE          user_hold_attr2;
   BYTE          user_hold_len;
   char          user_reasonforchat[78];
   char          user_callsign[12];
   WORD          user_msg_area;
   WORD          user_file_area;
   char          user_protocol;
   WORD          user_file_group;
   BYTE          user_last_birthday_check;
   char          user_sex;
   DWORD         user_xi_record;
   WORD          user_msg_group;
   BYTE          user_avatar;
   char          user_org[51];
   char          user_address[3][51];
   INT32         user_pwd_crc;
   INT32         user_logon_pwd_crc;
   char          user_last_cost_menu[9];
   WORD          user_menu_cost;
   BYTE          user_rip;
   BYTE          user_rip_ver;
   BYTE          user_attrib3;
   BOOL          user_expert;
   char          system_last_handle[36];

   /* Door information file statistics. */
   BYTE          od_info_type;
   BYTE          od_extended_info;
   WORD          od_node;
   BYTE          od_ra_info;

   /* Current program settings. */
   BOOL          od_always_clear;
   BOOL          od_force_local;
   BOOL          od_chat_active;
   BYTE          od_current_statusline;
   INT16         od_error;
   BYTE          od_last_input;
   BOOL          od_logfile_disable;
   char          od_logfile_name[80];
   WORD          od_maxtime;
   INT16         od_maxtime_deduction;
   BOOL          od_okaytopage;
   INT16         od_pagestartmin;
   INT16         od_pageendmin;
   BOOL          od_page_pausing;
   INT16         od_page_statusline;
   BOOL          od_user_keyboard_on;
   BOOL          od_update_status_now;
   INT16         od_cur_attrib;

   /* OpenDoors customization settings. */
   char          od_box_chars[8];
   char          od_cfg_text[49][33];
   char          od_cfg_lines[25][33];
   OD_COMPONENT  *od_config_file;
   const char *  od_config_filename;
   void          (ODCALLBACK *od_config_function)(char *keyword,
                     char *options);
   char          od_color_char;
   char          od_color_delimiter;
   char          od_color_names[12][33];
   BOOL          od_clear_on_exit;
   BOOL          (ODCALLBACK *od_cmd_line_flag_handler)(
                     const char *pszKeyword);
   void          (ODCALLBACK *od_cmd_line_handler)(char *pszKeyword,
                     char *pszOptions);
   void          (ODCALLBACK *od_cmd_line_help_func)(void);
   void          (ODCALLBACK *od_default_personality)(BYTE operation);
   BOOL          od_default_rip_win;
   WORD          od_disable;
   char          od_disable_dtr[40];
   BOOL          od_disable_inactivity;
   BOOL          od_emu_simulate_modem;
   BYTE          od_errorlevel[8];
   BOOL          od_full_color;
   BOOL          od_full_put;
   WORD          od_in_buf_size;
   INT16         od_inactivity;
   INT16         od_inactive_warning;
   BOOL          od_internal_debug;
   tODMilliSec   od_max_key_latency;
   char          od_list_pause;
   char          od_list_stop;
   OD_COMPONENT  *od_logfile;
   char          *od_logfile_messages[14];
   OD_COMPONENT  *od_mps;
   BOOL          od_nocopyright;
   BOOL          od_noexit;
   BOOL          od_no_ra_codes;
   BYTE          od_page_len;
   char          od_prog_copyright[40];
   char          od_prog_name[40];
   char          od_prog_version[40];
   DWORD         od_reg_key;
   char          od_reg_name[36];
   BOOL          od_silent_mode;
   BOOL          od_status_on;
   BOOL          od_spawn_freeze_time;
   BOOL          od_swapping_disable;
   BOOL          od_swapping_noems;
   char          od_swapping_path[80];

   /* Custom function hooks. */
   void          (ODCALLBACK *od_no_file_func)(void);
   void          (ODCALLBACK *od_before_exit)(void);
   void          (ODCALLBACK *od_cbefore_chat)(void);
   void          (ODCALLBACK *od_cafter_chat)(void);
   void          (ODCALLBACK *od_cbefore_shell)(void);
   void          (ODCALLBACK *od_cafter_shell)(void);
   void          (ODCALLBACK *od_config_callback)(void);
   void          (ODCALLBACK *od_help_callback)(void);
   void          (ODCALLBACK *od_ker_exec)(void);
   void          (ODCALLBACK *od_local_input)(INT16 key);
   void          (ODCALLBACK *od_time_msg_func)(char *string);

   /* OpenDoors function key customizations. */
   WORD          key_chat;
   WORD          key_dosshell;
   WORD          key_drop2bbs;
   WORD          key_hangup;
   WORD          key_keyboardoff;
   WORD          key_lesstime;
   WORD          key_lockout;
   WORD          key_moretime;
   WORD          key_status[9];
   WORD          key_sysopnext;

   /* Additional function keys. */
   BYTE          od_num_keys;
   INT16         od_hot_key[16];
   INT16         od_last_hot;
   void          (ODCALLBACK *od_hot_function[16])(void);

   /* OpenDoors prompt customizations. */
   char *        od_after_chat;
   char *        od_after_shell;
   char *        od_before_chat;
   char *        od_before_shell;
   char *        od_chat_reason;
   char *        od_continue;
   char          od_continue_yes;
   char          od_continue_no;
   char          od_continue_nonstop;
   char *        od_day[7];
   char *        od_hanging_up;
   char *        od_exiting;
   char *        od_help_text;
   char *        od_help_text2;
   char *        od_inactivity_timeout;
   char *        od_inactivity_warning;
   char *        od_month[12];
   char *        od_no_keyboard;
   char *        od_no_sysop;
   char *        od_no_response;
   char *        od_no_time;
   char *        od_offline;
   char *        od_paging;
   char *        od_press_key;
   char *        od_sending_rip;
   char *        od_status_line[3];
   char *        od_sysop_next;
   char *        od_time_left;
   char *        od_time_warning;
   char *        od_want_chat;
   const char *  od_cmd_line_help;

   /* OpenDoors color customizations. */
   BYTE          od_chat_color1;
   BYTE          od_chat_color2;
   BYTE          od_list_comment_col;
   BYTE          od_list_name_col;
   BYTE          od_list_offline_col;
   BYTE          od_list_size_col;
   BYTE          od_list_title_col;
   BYTE          od_local_win_col;
   BYTE          od_continue_col;
   BYTE          od_menu_title_col;
   BYTE          od_menu_border_col;
   BYTE          od_menu_text_col;
   BYTE          od_menu_key_col;
   BYTE          od_menu_highlight_col;
   BYTE          od_menu_highkey_col;

   /* Platform-specific settings. */
#ifdef ODPLAT_WIN32
   HICON         od_app_icon;
   int           od_cmd_show;
#endif /* ODPLAT_WIN32 */
} tODControl;

/* Restore original structure alignment, if possible. */
#if defined(ODPLAT_NIX) || (defined(ODPLAT_WIN32) && !defined(__WATCOMC__))
#pragma pack(pop)
#elif defined(ODPLAT_DOS) && defined(_MSC_VER)
#pragma pack()
#elif defined(ODPLAT_WIN32) || defined(ODPLAT_DOS32) || \
   (defined(ODPLAT_DOS) && defined(__WATCOMC__))
#pragma pack( __pop )
#endif


/* Borrowed read-only snapshot. Available from od_before_exit onward,
 * including after a returning od_exit(). The library owns this storage. */
typedef struct
{
   BYTE reason;
   INT errorlevel;
   BOOL hangup;
   INT16 minutes_remaining;
   BOOL ansi;
   BOOL rip;
} tODExitInfo;

typedef struct
{
   WORD columns, rows, page_length;
   BYTE column_source, row_source, page_source;
} tODGeometry;

/* Counted CP437 bytes borrowed for a single call. */
typedef struct
{
   const char *data;
   INT size;
   BYTE attribute;
} tODLiteralRun;

/* Supply exactly one page of labels and an absolute first record. */
typedef struct
{
   DWORD first, total;
   WORD size;
   BYTE label_attribute, prompt_attribute;
   const char *previous, *next, *quit;
} tODChoicePage;

/* Caller-owned logical page. Zero rows selects nonstop display. */
typedef struct
{
   WORD rows, lines;
   BYTE after_cr;
} tODPager;

/* The od_control external variable. */
#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */
OD_API_VAR_DECL tODControl 
#ifndef _WIN32	/* warning C4229: anachronism used : modifiers on data are ignored */
OD_GLOBAL_CONV 
#endif
od_control;
#ifdef __cplusplus
}
#endif /* __cplusplus */


/* ========================================================================= */
/* OpenDoors API function prototypes.                                        */
/* ========================================================================= */

/* Programs interface with OpenDoors by calling any of the OpenDoors API
 * functions. A summary of these functions appears below, followed by the
 * function definition prototypes. Full information on these functions is
 * provided by the OpenDoors manual. Functions denoted (ANS/AVT) require ANSI
 * or AVATAR display modes to be active.
 *
 * OUTPUT FUNCTIONS - TEXT DISPLAY
 *    od_printf()             - Performs formatted output, with color settings
 *    od_disp_str()           - Displays a normal, nul-terminated string.
 *    od_disp()               - Sends chars to modem, with/without local echo
 *    od_enable_unsolicited_output() - Defers or resumes kernel output.
 *    od_send()               - Sends remote bytes with a deadline and count.
 *    od_disp_emu()           - Displays a string, translating ANSI/AVT codes
 *    od_repeat()             - Efficiently displays a character repeatedly
 *    od_putch()              - Displays a single character.
 *
 * OUTPUT FUNCTIONS - COLOUR AND CURSOR CONTROL
 *    od_set_color()          - Sets color according to fore/background values
 *    od_set_attrib()         - Sets color to specified IBM-PC attribute
 *    od_set_cursor()         - Positions cursor on screen            (ANS/AVT)
 *    od_get_cursor()         - Estimates the current cursor position on screen
 *
 * OUTPUT FUNCTIONS - SCREEN MANIPULATION
 *    od_clr_scr()            - Clears the screen
 *    od_save_screen()        - Saves the contents of entire screen
 *    od_restore_screen()     - Restores the contents of entire screen
 *    od_save_screen_size()   - Gets size for an extended screen snapshot
 *    od_save_screen_ex()     - Saves a size-aware extended screen snapshot
 *    od_restore_screen_ex()  - Restores a size-aware extended snapshot
 *
 * OUTPUT FUNCTIONS - BLOCK MANIPULATION
 *    od_clr_line()           - Clears the remainder of the current line
 *    od_gettext()            - Gets the contents a block of screen   (ANS/AVT)
 *    od_puttext()            - Displays block stored by gettext()    (ANS/AVT)
 *    od_scroll()             - Scrolls a portion of the screen       (ANS/AVT)
 *
 * OUTPUT FUNCTIONS - WINDOWS & MENUS
 *    od_draw_box()           - Draws a box on the screen             (ANS/AVT)
 *    od_window_create()      - Creates a window, storing underlying  (ANS/AVT)
 *    od_window_remove()      - Removes window, restoring underlying  (ANS/AVT)
 *    od_popup_menu()         - Displays popup menu with "light" bar  (ANS/AVT)
 *
 * OUTPUT FUNCTIONS - FILE DISPLAY
 *    od_send_file()          - Displays an ASCII/ANSI/AVATAR/RIP file
 *    od_hotkey_menu()        - Displays ASC/ANS/AVATAR/RIP menu, with hotkeys
 *    od_list_files()         - Lists files avail for download using FILES.BBS
 *
 * INPUT FUNCTIONS
 *    od_get_answer()         - Inputs a key, allowing only specified responses
 *    od_get_key()            - Inputs a key, optionally waiting for next key
 *    od_get_input()          - Obtains next input, with translation
 *    od_get_input_until()    - Obtains input before a session-time deadline
 *    od_print_batch()      - Displays literal runs in temporary colors
 *    od_finish_page()      - Flushes a pending carriage return
 *    od_page_chunk()       - Outputs CP437 up to a page boundary
 *    od_pause()             - Waits for a key or Enter
 *    od_select_page()       - Chooses from a single page of labels
 *    od_select()            - Chooses from numbered text pages
 *    od_read_integer()      - Reads a bounded signed decimal integer
 *    od_read_prompt()       - Reads an editable line, character or answer
 *    od_input_str()          - Inputs string of specified length from keyboard
 *    od_edit_str()           - Fancy formatted string input function (ANS/AVT)
 *    od_clear_keybuffer()    - Removes any waiting keys in keyboard buffer
 *    od_multiline_edit()     - Edits text that spans multiple lines  (ANS/AVT)
 *    od_key_pending()        - Returns TRUE if a key is waiting to be processed
 *
 * COMMON DOOR ACTIVITY FUNCTIONS
 *    od_can_page()          - Checks paging policy without prompting
 *    od_page()               - Allows user to page sysop
 *    od_spawn()              - Suspends OpenDoors & starts another program
 *    od_spawnvpe()           - Like od_spawn, but with more options
 *    od_log_write()          - Writes a logfile entry
 *    od_parse_cmd_line()     - Handles standard command-line parameters
 *
 * SPECIAL CONTROL FUNCTIONS
 *    od_init()               - Forces OpenDoors initialization
 *    od_color_config()       - Translates color description to color value
 *    od_add_personality()    - Adds another local interface personality
 *    od_set_statusline()     - Sets the current status line setting
 *    od_autodetect()         - Determines the remote system terminal type
 *    od_kernel()             - Call when not calling other functions
 *    od_reset_inactivity()   - Restarts the caller inactivity interval
 *    od_exit()               - Ends OpenDoors program
 *    od_get_exit_info()      - Reads the saved shutdown snapshot
 *    od_set_door_time_limit() - Changes the independent door deadline
 *    od_set_silent()         - Changes the live silent-mode flag
 *    od_carrier()            - Indicates whether remote connection is present
 *    od_set_dtr()            - Raises / lowers the DTR signal to the modem
 *    od_set_port()           - Selects a port before initialization
 *    od_chat()               - Manually starts chat mode
 *    od_sleep()              - Yield to other processes
 *    od_get_time()           - Gets elapsed session time
 *    od_is_stream_socket()  - Probes a borrowed inherited handle
 *    od_lock_file()       - Uses native paths with a chosen lock strategy
 *    od_unlock_file()        - Releases a session-independent file lock
 *    od_reserve_configure()  - Selects a shared reservation registry
 *    od_reserve_request()    - Enters a named reservation queue
 *    od_reserve_wait()       - Waits for a relative reservation timeout
 *    od_reserve_wait_until() - Waits until a session-time deadline
 *    od_reserve_end()        - Leaves the current reservation queue
 *    od_get_user_8bit()      - Reports eight-bit caller data support
 *    od_get_user_id()        - Returns a stable caller identifier
 *    od_set_user_8bit()      - Records eight-bit caller data support
 *    od_control_get()        - Returns a pointer to the od_control structure.
 *    od_local_display_is_tty() - Reports whether the local display uses a tty.
 */
ODAPIDEF BOOL ODCALL   od_add_personality(const char *pszName, BYTE btOutputTop,
                          BYTE btOutputBottom,
                          OD_PERSONALITY_PROC *pfPerFunc);
ODAPIDEF void ODCALL   od_autodetect(INT nFlags);
ODAPIDEF BOOL ODCALL   od_carrier(void);
#ifdef ODPLAT_NIX
ODAPIDEF void ODCALL   od_notify_hangup(void);
#endif
ODAPIDEF void ODCALL   od_chat(void);
ODAPIDEF void ODCALL   od_clear_keybuffer(void);
ODAPIDEF void ODCALL   od_clr_line(void);
ODAPIDEF void ODCALL   od_clr_scr(void);
ODAPIDEF BYTE ODCALL   od_color_config(char *pszColorDesc);
ODAPIDEF tODControl *  ODCALL od_control_get(void);
ODAPIDEF const tODExitInfo * ODCALL od_get_exit_info(void);
/* -1 until host returns finish, ERR_NONE or the native writeback error. */
/* All outputs are optional. The path is owned by OpenDoors. */
ODAPIDEF INT ODCALL od_get_writeback_info(const char **path, INT *issue, INT *reason);
ODAPIDEF BOOL ODCALL   od_set_door_deadline(DWORD seconds, WORD millis, DWORD warningSeconds);
ODAPIDEF BOOL ODCALL   od_clear_door_deadline(void);
ODAPIDEF BOOL ODCALL   od_set_door_messages(const char *warning, const char *expiry);
ODAPIDEF INT ODCALL    od_get_time_budget(DWORD *seconds, DWORD *sample_seconds,
                          WORD *sample_milliseconds);
ODAPIDEF INT ODCALL    od_get_launch_info(BOOL *local, const char **id,
                          const char **number, BOOL *has_source_key);
ODAPIDEF BOOL ODCALL   od_set_door_time_limit(DWORD seconds, DWORD warningSeconds);
ODAPIDEF BOOL ODCALL   od_set_silent(BOOL silent);
ODAPIDEF BOOL ODCALL   od_local_display_is_tty(void);
ODAPIDEF int ODCALL    od_local_bitmap_open(const tODBitmapMode *mode,
                                         tODBitmap **out);
ODAPIDEF int ODCALL    od_local_bitmap_present(tODBitmap *bitmap,
                                            const tODBitmapFrame *frame);
ODAPIDEF int ODCALL    od_local_bitmap_wait(tODBitmap *bitmap,
                                         tODBitmapEvent *event,
                                         tODMilliSec timeout);
ODAPIDEF int ODCALL    od_local_bitmap_set_pointer_visible(
                                         tODBitmap *bitmap, BOOL visible);
ODAPIDEF void ODCALL   od_local_bitmap_close(tODBitmap *bitmap);
ODAPIDEF BOOL ODCALL   od_supports_color(void);
ODAPIDEF size_t ODCALL od_fit_utf8(char *data, size_t length, size_t cells,
                          BYTE replacement);
ODAPIDEF size_t ODCALL od_fit_text(char *data, size_t length, size_t cells);
ODAPIDEF const char * ODCALL od_display_name(void);
ODAPIDEF BOOL ODCALL   od_is_stream_socket(DWORD_PTR handle);
typedef struct ODTerminal tODTerminal;
typedef struct ODCanvas tODCanvas;
typedef struct
{
   DWORD scalar;
   BYTE width, attribute, foreground, background;
} tODGlyph;
ODAPIDEF tODCanvas * ODCALL od_canvas_create(WORD columns, WORD rows);
ODAPIDEF void ODCALL od_canvas_free(tODCanvas *canvas);
ODAPIDEF BOOL ODCALL od_canvas_put(tODCanvas *canvas, WORD column, WORD row,
                                   const tODGlyph *glyph);
ODAPIDEF WORD ODCALL od_canvas_capabilities(tODCanvas *canvas, tODTerminal *terminal, WORD flags);
ODAPIDEF BOOL ODCALL od_canvas_present(tODCanvas *canvas, tODTerminal *terminal,
                            WORD flags, WORD left, WORD top);
ODAPIDEF void ODCALL od_canvas_invalidate(tODCanvas *canvas, BOOL remote);
ODAPIDEF tODTerminal * ODCALL od_terminal_open(void);
ODAPIDEF INT ODCALL    od_terminal_poll(tODTerminal *terminal, DWORD *key, BOOL *extended);
ODAPIDEF BOOL ODCALL   od_terminal_close(tODTerminal *terminal);
ODAPIDEF BOOL ODCALL   od_terminal_size(tODTerminal *terminal, WORD *columns, WORD *rows);
ODAPIDEF BOOL ODCALL   od_physical_size(WORD *columns, WORD *rows);
ODAPIDEF DWORD ODCALL  od_screen_generation(BOOL remote);
ODAPIDEF BOOL ODCALL   od_get_geometry(tODGeometry *result);
ODAPIDEF BOOL ODCALL   od_terminal_fits(WORD columns, WORD rows);
ODAPIDEF BOOL ODCALL   od_supports_cursor(void);
ODAPIDEF void ODCALL   od_write_literal(const char *data, INT size, INT attribute);
ODAPIDEF void ODCALL   od_disp(const char *pachBuffer, INT nSize, BOOL bLocalEcho);
ODAPIDEF void ODCALL   od_disp_emu(const char *pszToDisplay, BOOL bRemoteEcho);
ODAPIDEF void ODCALL   od_disp_str(const char *pszToDisplay);
ODAPIDEF BOOL ODCALL   od_draw_box(BYTE btLeft, BYTE btTop, BYTE btRight,
                          BYTE btBottom);
ODAPIDEF WORD ODCALL   od_edit_str(char *pszInput, char *pszFormat, INT nRow,
                          INT nColumn, BYTE btNormalColour,
                          BYTE btHighlightColour, char chBlank,
                          WORD nFlags);
ODAPIDEF BOOL ODCALL   od_enable_unsolicited_output(BOOL bEnable);
ODAPIDEF void ODCALL   od_exit(INT nErrorLevel, BOOL bTermCall);
ODAPIDEF void ODCALL   od_free_split_cmd_line(char **papszArguments);
ODAPIDEF char ODCALL   od_get_answer(const char *pszOptions);
ODAPIDEF void ODCALL   od_get_cursor(INT *pnRow, INT *pnColumn);
ODAPIDEF void ODCALL   od_get_time(DWORD *pdwSeconds,
                          WORD *pwMilliseconds);
#if defined(ODPLAT_WIN32) || defined(ODPLAT_NIX)
ODAPIDEF BOOL ODCALL   od_set_telnet_binary_fallback(BOOL receive, BOOL transmit);
ODAPIDEF BOOL ODCALL   od_get_telnet_binary(BOOL *receive, BOOL *transmit,
                          BOOL *reported);
#endif
ODAPIDEF BOOL ODCALL   od_get_user_8bit(void);
ODAPIDEF const char * ODCALL od_get_user_id(void);
ODAPIDEF void ODCALL   od_get_input_time(DWORD *seconds, WORD *milliseconds);
ODAPIDEF BOOL ODCALL   od_poll_input(tODInputEvent *event, WORD flags,
                          DWORD *seconds, WORD *milliseconds);
ODAPIDEF BOOL ODCALL   od_get_input(tODInputEvent *pInputEvent,
                          tODMilliSec TimeToWait, WORD wFlags);
ODAPIDEF BOOL ODCALL   od_get_input_until(tODInputEvent *pInputEvent,
                          DWORD dwSeconds, WORD wMilliseconds, WORD wFlags);
ODAPIDEF void ODCALL   od_set_input_pending(BOOL pending);
ODAPIDEF void ODCALL   od_set_input_utf8(BOOL enabled);
ODAPIDEF int ODCALL    od_unicode_to_cp437(DWORD codepoint);
ODAPIDEF DWORD ODCALL  od_cp437_to_unicode(BYTE character);
ODAPIDEF size_t ODCALL od_utf8_to_cp437(char *dest, size_t dest_size,
                          const char *src, unsigned char replacement);
ODAPIDEF size_t ODCALL od_cp437_to_utf8(char *dest, size_t dest_size,
                          const char *src);
ODAPIDEF BOOL ODCALL   od_key_pending(void);
ODAPIDEF char ODCALL   od_get_key(BOOL bWait);
ODAPIDEF BOOL ODCALL   od_gettext(INT nLeft, INT nTop, INT nRight,
                          INT nBottom, void *pBlock);
ODAPIDEF char ODCALL   od_hotkey_menu(char *pszFileName, char *pszHotKeys,
                          BOOL bWait);
ODAPIDEF void ODCALL   od_init(void);
ODAPIDEF const char * ODCALL od_inspect_dropfile(const char *path, INT mode,
                          const INT *formats, WORD count, const tODCaller **result,
                          INT *category, char *failed, size_t capacity, INT *reason);
ODAPIDEF BOOL ODCALL   od_get_dropfile_source(const tODCaller *caller,
                          tODDropSource *source);
ODAPIDEF INT ODCALL    od_check_wildcat(const tODCaller *caller, const char *path,
                          BOOL explicitPath, char *failed, size_t capacity, INT *reason);
ODAPIDEF BOOL ODCALL   od_local_stdio_compatible(const char *path, BOOL explicitPath);
ODAPIDEF BOOL ODCALL   od_get_dropfile_transport(const tODCaller *caller,
                          tODTransport *transport);
ODAPIDEF void ODCALL   od_free_dropfile(const tODCaller *caller);
ODAPIDEF void ODCALL   od_init_from(const tODCaller *caller);
ODAPIDEF BOOL ODCALL   od_print_batch(const tODLiteralRun *runs, INT count);
ODAPIDEF BOOL ODCALL   od_finish_page(tODPager *page);
ODAPIDEF INT ODCALL    od_page_chunk(tODPager *page, const char *data, INT size);
ODAPIDEF INT ODCALL    od_pause(DWORD *key, const char *message,
                          BOOL enter_only, const tODReadOptions *options);
ODAPIDEF INT ODCALL    od_select_page(DWORD *index, const char *const *items,
                          WORD count, const tODChoicePage *page,
                          const tODReadOptions *options);
ODAPIDEF INT ODCALL    od_select(WORD *index, const char *const *items,
                          WORD count, WORD page_size, const tODReadOptions *options);
ODAPIDEF INT ODCALL    od_read_integer(INT32 *result, INT32 minimum,
                          INT32 maximum, const char *invalid,
                          const tODReadOptions *options, INT attribute);
ODAPIDEF INT ODCALL    od_read_prompt(char *buffer, WORD size,
                          const char *choices, const tODReadOptions *options);
ODAPIDEF void ODCALL   od_input_str(char *pszInput, INT nMaxLength,
                          unsigned char chMin, unsigned char chMax);
ODAPIDEF void ODCALL   od_kernel(void);
ODAPIDEF BOOL ODCALL   od_list_files(char *pszFileSpec);
ODAPIDEF BOOL ODCALL   od_log_write(const char *pszMessage);
ODAPIDEF INT ODCALL    od_multiline_edit(char *pszBufferToEdit,
                          UINT unBufferSize, tODEditOptions *pEditOptions);
ODAPIDEF BOOL ODCALL   od_can_page(void);
ODAPIDEF void ODCALL   od_page(void);
#ifdef ODPLAT_WIN32
ODAPIDEF void ODCALL   od_parse_cmd_line(LPSTR pszCmdLine);
ODAPIDEF void ODCALL   od_parse_cmd_line_cons(INT nArgCount,
                          char *papszArguments[]);
#else /* !ODPLAT_WIN32 */
ODAPIDEF void ODCALL   od_parse_cmd_line(INT nArgCount,
                          char *papszArguments[]);
#endif /* !ODPLAT_WIN32 */
ODAPIDEF INT ODCALL    od_popup_menu(char *pszTitle, char *pszText,
                          INT nLeft, INT nTop, INT nLevel, WORD uFlags);
ODAPIDEF void ODVCALL  od_printf(const char *pszFormat, ...);
ODAPIDEF void ODCALL   od_putch(char chToDisplay);
ODAPIDEF BOOL ODCALL   od_puttext(INT nLeft, INT nTop, INT nRight,
                          INT nBottom, void *pBlock);
ODAPIDEF void ODCALL   od_repeat(char chValue, BYTE btTimes);
ODAPIDEF tODReserveResult ODCALL od_lock_file(const tODPathChar *path, BOOL shared,
                          tODMilliSec timeout, INT strategy, tODFileLock **result,
                          tODLockError *error);
ODAPIDEF BOOL ODCALL   od_unlock_file(tODFileLock *ticket);
ODAPIDEF BOOL ODCALL   od_reserve_configure(const char *pszPath);
ODAPIDEF BOOL ODCALL   od_reserve_request(const char *pszName);
ODAPIDEF tODReserveResult ODCALL od_reserve_wait(tODMilliSec Milliseconds);
ODAPIDEF tODReserveResult ODCALL od_reserve_wait_until(DWORD dwSeconds,
                          WORD wMilliseconds);
ODAPIDEF BOOL ODCALL   od_reserve_end(void);
ODAPIDEF BOOL ODCALL   od_reset_inactivity(void);
ODAPIDEF BOOL ODCALL   od_restore_screen(void *pBuffer);
ODAPIDEF BOOL ODCALL   od_save_screen(void *pBuffer);
ODAPIDEF DWORD ODCALL  od_save_screen_size(void);
ODAPIDEF BOOL ODCALL   od_save_screen_ex(void *pBuffer, DWORD dwBufferSize);
ODAPIDEF BOOL ODCALL   od_restore_screen_ex(const void *pBuffer,
                          DWORD dwBufferSize);
ODAPIDEF BOOL ODCALL   od_scroll(INT nLeft, INT nTop, INT nRight,
                          INT nBottom, INT nDistance, WORD nFlags);
ODAPIDEF tODSendResult ODCALL od_send(const void *pBuffer, INT nSize,
                          INT *pnSent, tODMilliSec TimeToWait);
ODAPIDEF BOOL ODCALL   od_send_file(const char *pszFileName);
ODAPIDEF BOOL ODCALL   od_send_file_section(char *pszFileName, char *pszSectionName);
ODAPIDEF void ODCALL   od_set_attrib(INT nColour);
ODAPIDEF void ODCALL   od_set_color(INT nForeground, INT nBackground);
ODAPIDEF void ODCALL   od_set_cursor(INT nRow, INT nColumn);
ODAPIDEF BOOL ODCALL   od_try_set_cursor(INT nRow, INT nColumn);
ODAPIDEF void ODCALL   od_set_dtr(BOOL bHigh);
ODAPIDEF BOOL ODCALL   od_set_port(INT nPort);
ODAPIDEF BOOL ODCALL   od_set_dropfile_path(const char *path);
ODAPIDEF size_t ODCALL od_get_dropfile_path(char *buffer, size_t size);
ODAPIDEF BOOL ODCALL   od_set_overrides(WORD fields);
ODAPIDEF BOOL ODCALL   od_set_personality(const char *pszName);
ODAPIDEF void ODCALL   od_set_statusline(INT nSetting);
ODAPIDEF BOOL ODCALL   od_set_user_8bit(BOOL bEightBit);
ODAPIDEF void ODCALL   od_sleep(tODMilliSec Milliseconds);
ODAPIDEF BOOL ODCALL   od_spawn(const char *pszCommandLine);
ODAPIDEF INT16 ODCALL  od_spawnvpe(INT16 nModeFlag, const char *pszPath,
                          const char *const papszArg[], const char *const papszEnv[]);
ODAPIDEF char ** ODCALL od_split_cmd_line(const char *pszCmdLine, INT *nArgCount);
ODAPIDEF void * ODCALL od_window_create(INT nLeft, INT nTop, INT nRight,
                          INT nBottom, char *pszTitle, BYTE btBorderCol,
                          BYTE btTitleCol, BYTE btInsideCol, INT nReserved);
ODAPIDEF BOOL ODCALL   od_window_remove(void *pWinInfo);

#if defined(ODPLAT_WIN32) && defined(OD_WINDOWS_CONSOLE) \
   && !defined(BUILDING_OPENDOORS)
#define od_parse_cmd_line od_parse_cmd_line_cons
#endif


/* ========================================================================= */
/* Definitions for compatibility with previous versions.                     */
/* ========================================================================= */

/* Alternative spelling for the word color (colour). */
#define od_chat_colour1                od_chat_color1
#define od_chat_colour2                od_chat_color2
#define od_colour_char                 od_color_char
#define od_colour_delimiter            od_color_delimiter
#define od_colour_names                od_color_names
#define od_full_colour                 od_full_color
#define od_colour_config               od_color_config
#define od_set_colour                  od_set_color

/* Definitions for renamed od_control members and manifest constants. */
#define key_help                       key_status[6]
#define key_nohelp                     key_status[0]
#define user_credit                    user_net_credit
#define caller_netmailentered          user_netmailentered
#define caller_echomailentered         user_echomailentered
#define caller_logintime               user_logintime
#define caller_logindate               user_logindate
#define caller_timelimit               user_timelimit
#define caller_loginsec                user_loginsec
#define caller_credit                  user_credit
#define caller_userrecord              user_num
#define caller_readthru                user_readthru
#define caller_numpages                user_numpages
#define caller_downlimit               user_downlimit
#define caller_timeofcreation          user_timeofcreation
#define caller_logonpassword           user_logonpassword
#define caller_wantchat                user_wantchat
#define caller_ansi                    user_ansi
#define ra_deducted_time               user_deducted_time
#define ra_menustack                   user_menustack
#define ra_menustackpointer            user_menustackpointer
#define ra_userhandle                  user_handle
#define ra_comment                     user_comment
#define ra_firstcall                   user_firstcall
#define ra_combinedrecord              user_combinedrecord
#define ra_birthday                    user_birthday
#define ra_subdate                     user_subdate
#define ra_screenwidth                 user_screenwidth
#define ra_msg_area                    user_msg_area
#define ra_file_area                   user_file_area
#define ra_language                    user_language
#define ra_date_format                 user_date_format
#define ra_forward_to                  user_forward_to
#define ra_error_free                  user_error_free
#define ra_sysop_next                  sysop_next
#define ra_emsi_session                user_emsi_session
#define ra_emsi_crtdef                 user_emsi_crtdef
#define ra_emsi_protocols              user_emsi_protocols
#define ra_emsi_capabilities           user_emsi_capabilities
#define ra_emsi_requests               user_emsi_requests
#define ra_emsi_software               user_emsi_software
#define ra_hold_attr1                  user_hold_attr1
#define ra_hold_attr2                  user_hold_attr2
#define ra_hold_len                    user_hold_len
#define caller_usernum                 user_num
#define caller_callsign                user_callsign
#define caller_sex                     user_sex
#define od_avatar                      user_avatar
#define B_YELLOW                       L_YELLOW
#define B_WHITE                        L_WHITE
#define od_rbbs_node                   od_node
#define STATUS_USER1                   STATUS_ALTERNATE_1
#define STATUS_USER2                   STATUS_ALTERNATE_2
#define STATUS_USER3                   STATUS_ALTERNATE_3
#define STATUS_USER4                   STATUS_ALTERNATE_4
#define STATUS_SYSTEM                  STATUS_ALTERNATE_5
#define STATUS_HELP                    STATUS_ALTERNATE_7
#define od_registered_to               od_control.od_reg_name
#define od_registration_key            od_control.od_reg_key
#define od_program_name                od_control.od_prog_name
#define od_log_messages                od_control.od_logfile_messages
#define od_config_text                 od_control.od_cfg_text
#define od_config_lines                od_control.od_cfg_lines
#define od_config_colours              od_control.od_colour_names
#define od_config_colors               od_control.od_colour_names
#define config_file                    od_config_file
#define config_filename                od_config_filename
#define config_function                od_config_function
#define default_personality            od_default_personality
#define logfile                        od_logfile
#define mps                            od_mps
#define od_kernal                      od_kernel

/* Obsolete functions. */
#define od_init_with_config(filename,function)\
                                  od_control.config_file=INCLUDE_CONFIG_FILE;\
                                  od_control.config_filename=filename;\
                                  od_control.config_function=function;\
                                  od_init()
ODAPIDEF BOOL ODCALL                   od_log_open(void);
#if __cplusplus < 201103L
ODAPIDEF void ODCALL                   od_emulate(register char in_char);
#else
ODAPIDEF void ODCALL                   od_emulate(char in_char);
#endif

#endif /* _INC_OPENDOOR */

/*
 * Common functions, data structures, and directives used by all uMRC programs.
 * 
 * 
 */

#define TITLE "uMRC"

// The Protocol Version should only change 
// if it changes at the MRC Server.
// see: https://bbswiki.bottomlessabyss.net/index.php?title=MRCDoc:MRC_Protocol
#define PROTOCOL_VERSION "1.3"

// When building a new executable, update the 
// following, especially the author info and
// date of the last code change. The uMRC Version
// should be numeric and incremented when any 
// significant modification is made to the code, 
// keeping to 3 digits 
// (e.g.: "101", "102", "103", etc...).
#define UMRC_VERSION "109"
#define YEAR_AND_AUTHOR "2026 Craig Hendricks (aka Codefenix)"
#define AUTHOR_INITIALS "cf" // alias initials
#define LAST_CODE_CHANGE "2026-12-28"


// These defaults should remain the same, and
// not be changed without a good reason.
#define CONFIG_FILE "mrc.cfg"
#define MRC_STATS_FILE "mrcstats.dat"
#define LOG_FILE "umrc.log"
#define USER_DATA_DIR "userdata"
#define MSG_LEN 141
#define MSG_LEN_EXT 281
#define PACKET_LEN 513
#define DATA_LEN 12228
#define RECV_LEN 8192
#define MAX_PACKET_BYTES 65536   // longest single packet (line) accepted from the network; anything longer is dropped
#define MAX_CLIENTS 50


#if defined(WIN32) || defined(_MSC_VER)

#define PLATFORM "Windows"
#define PATH_SEP '\\'
#include <windows.h>
#include <conio.h>
HANDLE hCon; // needed for setting console colors and clearing screen

#else

#if defined(__APPLE__)
#define PLATFORM "macOS"
#elif defined(__FreeBSD__)
#define PLATFORM "FreeBSD"
#elif defined(__linux__)
#define PLATFORM "Linux"
#elif defined(__unix__)
#define PLATFORM "OtherNix"
#else
#define PLATFORM "Other"
#endif
#define PATH_SEP '/'

#include <unistd.h>
#include <termios.h>
#include <sys/types.h>
#include <errno.h>
#include <stdarg.h>

// NOTE: strncpy()/strcat() do NOT provide the same safety guarantees as the
// Windows secure-CRT strcpy_s/strncpy_s/strcat_s functions they were standing
// in for: strncpy() does not guarantee NUL-termination when the source is
// >= the destination size, and plain strcat() ignores any size bound
// entirely. Both gaps allowed real overflow/over-read bugs on Linux/macOS
// builds. These now route through bounds-checked, always-NUL-terminating
// helpers (defined in common.c) instead.
int safe_strcpy_s(char* dest, size_t destsize, const char* source);
int safe_strncpy_s(char* dest, size_t destsize, const char* source, size_t count);
int safe_strcat_s(char* dest, size_t destsize, const char* source);

#define strcpy_s(dest, count, source)                         safe_strcpy_s((dest), (count), (source))
#define strncpy_s(dest, sizeofDest, source, max)              safe_strncpy_s((dest), (sizeofDest), (source), (max))
#define strcat_s(dest, max, source)                           safe_strcat_s((dest), (max), (source))
#define _strdup(s)                                            strdup((s))
#define _stricmp(s1, s2)                                      strcasecmp((s1), (s2))
#define _strnicmp(s1, s2, n)                                  strncasecmp((s1), (s2), (n))             
#define strtok_s(s, d, context)                               strtok_r((s), (d), (context))
#define closesocket(handle)                                   close((handle))
#define EnterCriticalSection(cs)                              pthread_mutex_lock((cs))
#define LeaveCriticalSection(cs)                              pthread_mutex_unlock((cs))

#define INVALID_SOCKET   ~0
#define SOCKET_ERROR     -1
#define SD_SEND          SHUT_WR
#define WSAEMSGSIZE      EMSGSIZE

typedef int       SOCKET;    
typedef void*     HANDLE;      

static struct termios old,current;
void initTermios(int echo);
void resetTermios(void);
char _getch();
void Sleep(int ms);
int _snprintf_s(char* buffer, size_t sizeOfBuffer, size_t count, const char* format, ...);

#endif

#ifndef COMMON_H_   /* Include guard */
#define COMMON_H_

#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <stdbool.h>
#include <stdio.h>
#include <time.h>

/**
 * Reassembles a byte stream (a TCP connection) into newline-terminated lines of any
 * length, so a packet is never cut off or glued to the next one just because it was
 * longer than some fixed buffer or arrived in more than one read.
 */
struct lineBuffer {
    char* data;
    size_t start;        // index of the first unread byte
    size_t len;          // index one past the last byte held
    size_t cap;          // allocated size of data
    size_t maxLen;       // longest line (excluding its newline) that will be kept
    bool discarding;     // currently skipping the rest of an over-long line
    unsigned long dropped; // how many over-long lines have been discarded
};
void lineBufferInit(struct lineBuffer* lb, size_t maxLen);
void lineBufferFree(struct lineBuffer* lb);
bool lineBufferAppend(struct lineBuffer* lb, const char* bytes, size_t n);
char* lineBufferNextLine(struct lineBuffer* lb, bool keepNewline);


#pragma region ARC_TYPES
#if defined(__x86_64__) || defined(_M_X64)
#define ARC "x86_64"
#elif defined(i386) || defined(__i386__) || defined(__i386) || defined(_M_IX86)
#define ARC "x86"
#elif defined(__aarch64__) || defined(_M_ARM64)
#define ARC  "ARM64"
#else
#define ARC  "UNKNOWN"
#endif
#pragma endregion


#pragma region ANSI_CODES
#define CL "\x1b[2J\x1b[H\x1b[0m"
#define BK "\x1b[2;22;30m"
#define RE "\x1b[2;22;31m"
#define GR "\x1b[2;22;32m"
#define BR "\x1b[2;22;33m"
#define BL "\x1b[2;22;34m"
#define MA "\x1b[2;22;35m"
#define CY "\x1b[2;22;36m"
#define GY "\x1b[2;22;37m"
#define DG "\x1b[30;1m"
#define LR "\x1b[31;1m"
#define LG "\x1b[32;1m"
#define YE "\x1b[33;1m"
#define LB "\x1b[34;1m"
#define LM "\x1b[35;1m"
#define LC "\x1b[36;1m"
#define WH "\x1b[37;1m"
#define BBK "\x1b[40m"
#define BRE "\x1b[41m"
#define BGR "\x1b[42m"
#define BBR "\x1b[43m"
#define BBL "\x1b[44m"
#define BMA "\x1b[45m"
#define BCY "\x1b[46m"
#define BGY "\x1b[47m"
#pragma endregion


struct settings {
	char host[80];
	char port[6];
	bool ssl;
	char name[140];
	char soft[140];
	char web[140];
	char tel[140];
	char ssh[140];
	char sys[140];
	char dsc[140];
};

struct userdata {
    bool chatSounds;
    int userNumber;
    int chatterNameFgColor;
    int chatterNameBgColor;
    int textColor;
    char chatterName[36];
    char chatterNamePrefixFgColor;
    char chatterNamePrefixBgColor;
    char chatterNamePrefix;
    char chatterNameSuffix[33];
    char defaultRoom[30];
    char joinMessage[50];
    char exitMessage[50];
    char theme[20];
    char padding[2];       // the old implicit tail padding, made explicit so no existing offsets move
    bool showNicks;        // nick list sidebar shown (first byte beyond what pre-showNicks files contain)
    char reserved[15];     // spare room for future flags; keeps the file size stable
};

void writeToLog(char* msg, char* source, char* user);
void stripPipeCodes(char* str);
char* strReplace(char* orig, char* rep, char* with);
void removeChar(char* str, char c);
void replaceChar(char* str, char old, char new);
void removeSubstr(char* str, const char* sub);
void ustr(char* s);
void lstr(char* s);
int indexOfChar(char* s, char c);
void freeSplitResult(char** arr, int count);
int split(const char* txt, char delim, char*** tokens);
char* createPacket(char* fromUser, char* fromSite, char* fromRoom, char* toUser, char* msgExt, char* toRoom, char* body);
char* pipeToAnsi(char* str);
int countOfChars(char* str, char c);
int loadData(struct settings* data, char* filename);
size_t saveData(struct settings* data, char* filename);
int loadUser(struct userdata* data, char* filename);
size_t saveUser(struct userdata* data, char* filename);
void printPipeCodeString(char* str);
void clearScreen();


#endif

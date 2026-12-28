/*

 uMRC Client

 This is an OpenDoors door that interfaces with the uMRC Bridge and lets users
 chat with other users in MRC.

 



 */


#if defined(WIN32) || defined(_MSC_VER)
#define OD_WINDOWS_CONSOLE
#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>
#pragma comment (lib, "Ws2_32.lib")
#pragma comment (lib, "Mswsock.lib")
#pragma comment (lib, "AdvApi32.lib")

CRITICAL_SECTION gChattersLock;
CRITICAL_SECTION gScrollLock;   // guards gScrollBack/gMentions and pausing/resuming the chat (see resumeChat())
#else

#include <pthread.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <netdb.h>
#include <arpa/inet.h>
#include <dirent.h>
#include <sys/time.h>

static pthread_mutex_t gChattersLock = PTHREAD_MUTEX_INITIALIZER;
static pthread_mutex_t gScrollLock;   // guards gScrollBack/gMentions and pausing/resuming the chat; recursive, set up in main()
#endif

#include <sys/stat.h>

#include "OpenDoor.h"
#include "../common/common.h"
#include "func.h"

#define PROGRAM "umrc-client"
#define DEFAULT_ROOM "lobby"
#define DEFAULT_JOIN_MSG "|07- |11%s |03has arrived."
#define DEFAULT_EXIT_MSG "|07- |12%s |04has left chat."
#define CTCP_ROOM "ctcp_echo_channel"
#define CHAT_CURSOR "`flashing %s`\262`bright black`\372``"

bool gNoTimeout = false;
bool gRoomTopicChanged = false;
bool gLatencyChanged = false;
bool gUserCountChanged = false;
bool gMentionCountChanged = false;
/* Nick list sidebar (see drawNickList()). */
#define NICKLIST_WIDTH            22   // columns reserved at the right edge: separator + names + 1 spare column
#define NICKLIST_MIN_SCREEN_WIDTH 70   // refuse to show the sidebar on terminals narrower than this
#define NICKLIST_MAX_ROWS         255  // upper bound on visible names (a screen can't be taller than this)
#define NICKLIST_SCROLL_STEP      3    // names scrolled per key press
#define NICKLIST_KEY_UP           OD_KEY_F7   // hotkey: scroll the nick list up
#define NICKLIST_KEY_DOWN         OD_KEY_F8   // hotkey: scroll the nick list down
bool gNickListVisible = false;   // is the sidebar currently shown?
bool gNickListChanged = false;   // set by the incoming-message thread when a new USERLIST arrives
int gNickListScroll = 0;         // index of the first name shown in the sidebar

bool gServerStatsChanged = false;
bool gIsInChat = false;
bool gIsChatPaused = false;
int gMentionCount = 0;
int gChatterCount = 0;
int gTwitCount = 0;
int gBBSes = 0;
int gRooms = 0;
int gUsers = 0;
int gActivity = 0;
char gDisplayChatterName[80] = "";
char gRoom[30] = "";
char gTopic[55] = "";
char gLatency[6] = "";
char gFromSite[140] = "";
char gLastDirectMsgFrom[36] = "";
char gUserDataFile[260] = "";
char gTwitFile[260] = "";
char gUserIP[30] = "";

#define TOPIC_FG_DEFAULT_1 "bright white"
#define TOPIC_BG_DEFAULT_1 "black"
#define TOPIC_FG_DEFAULT_2 "white"
#define TOPIC_BG_DEFAULT_2 "black"
#define TOPIC_FG_DEFAULT_3 "bright black"
#define TOPIC_BG_DEFAULT_3 "black"
#define USERCOUNT_FG_DEFAULT "bright white"
#define USERCOUNT_BG_DEFAULT "black"
#define LATENCY_FG_DEFAULT "bright white"
#define LATENCY_BG_DEFAULT "black"
#define MENTIONS_FG_DEFAULT "bright white"
#define MENTIONS_BG_DEFAULT "black"
#define BUFFER_FG_DEFAULT_1 "bright white"
#define BUFFER_BG_DEFAULT_1 "black"
#define BUFFER_FG_DEFAULT_2 "white"
#define BUFFER_BG_DEFAULT_2 "black"
char gTopicFg1[20] = TOPIC_FG_DEFAULT_1;
char gTopicBg1[20] = TOPIC_BG_DEFAULT_1;
char gTopicFg2[20] = TOPIC_FG_DEFAULT_2;
char gTopicBg2[20] = TOPIC_BG_DEFAULT_2;
char gTopicFg3[20] = TOPIC_FG_DEFAULT_3;
char gTopicBg3[20] = TOPIC_BG_DEFAULT_3;
char gUserCountFg[20] = USERCOUNT_FG_DEFAULT;
char gUserCountBg[20] = USERCOUNT_BG_DEFAULT;
char gLatencyFg[20] = LATENCY_FG_DEFAULT;
char gLatencyBg[20] = LATENCY_BG_DEFAULT;
char gMentionsFg[20] = MENTIONS_FG_DEFAULT;
char gMentionsBg[20] = MENTIONS_BG_DEFAULT;
char gBufferFg1[20] = BUFFER_FG_DEFAULT_1;
char gBufferBg1[20] = BUFFER_BG_DEFAULT_1;
char gBufferFg2[20] = BUFFER_FG_DEFAULT_2;
char gBufferBg2[20] = BUFFER_BG_DEFAULT_2;

char* gScrollBack;
char* gMentions;

char** gTwits;
char** gChattersInRoom;

// dummy theme in case the theme file doesn't load properly
char gStatusThemeLine1[400] = "\325\315\315[                                                                 /help ]\315\315\270";
char gStatusThemeLine2[400] = "\324\315\315[ users:     ]\315\315[ latency:      ]\315\315\315[ mentions:     ]\315[ buffer:         ]\315\315\276";

struct messageQueue {
    char message[512];
    bool isMention;
};
struct messageQueue mq;

time_t gLastActTm;

#define DEFAULT_BRACKETS_COUNT 28
const char* DEFAULT_BRACKETS[DEFAULT_BRACKETS_COUNT] = {
    "<>",
    "{}",
    "[]",
    "()",
    "@@",
    "!!",
    ":)",
    "//",
    "==",
    "--",
    "++",
    "%%",
    "^^",
    "##",
    "$$",
    "**",
    "::",
    "..",
    "][",
    ">>",
    "(>",
    "[>",
    "{>",
    "@>",
    "#>",
    "%>",
    "&>",
    "}-"
};

const char* CURSOR_COLORS[16] = {
    "black",
    "blue",
    "green",
    "cyan",
    "red",
    "magenta",
    "brown",
    "grey",
    "bright black",
    "bright blue",
    "bright green",
    "bright cyan",
    "bright red",
    "bright magenta",
    "bright yellow",
    "bright white"
};

const char* ACTIVITY[4] = {
  "\x1b[30;1mNUL",   /*"`bright black`NUL``",*/
  "\x1b[33;1mLOW",   /*"`bright yellow`LOW``",*/
  "\x1b[32;1mMED",   /*"`bright green`MED``",*/
  "\x1b[31;1mHI"     /*"`bright red`HI``"*/
};

struct settings cfg;
struct userdata user;

SOCKET mrcSock = INVALID_SOCKET;


/**
 * Converts pipe/MCI codes in str to ANSI and displays it via od_disp_emu(),
 * then frees the converted string. pipeToAnsi() always returns a heap
 * string the caller must free -- use this instead of calling
 * od_disp_emu(pipeToAnsi(x), y) directly, which discarded the pointer and
 * leaked it (and pipeToAnsi()'s internal intermediate allocations) on every
 * single call.
 */
void dispEmuPipe(char* str, BOOL immediate) {
    char* ansi = pipeToAnsi(str);
    od_disp_emu(ansi, immediate);
    free(ansi);
}

/**
 *  Pauses and waits for any key input from the user.
 */
void doPause() {
    od_printf("\r\n `bright white`[`cyan`Press any key to continue`bright white`]`white` ");
    od_get_key(TRUE);
}

void printDivider() {	
	od_printf("`bright blue`");
	for (int i = 0; i < ((int)od_control.user_screenwidth) - 1; i++) {
		od_putch('_');	
	}
	od_printf("\r\n``");	
}

/**
 * This is basically a re-implementation of od_input_str
 * which handles both backspace and DEL, and clearly shows 
 * where text input ends.
 */
void getInputString(char* input, INT nMaxLength, unsigned char chMin, unsigned char chMax) {
    bool updateInput = false;
    char key = ' ';
    tODInputEvent InputEvent;
    for (int i = 0; i < nMaxLength; i++) {
        dispEmuPipe("|17 ", TRUE);
    }
    for (int i = 0; i < nMaxLength; i++) {
        od_putch('\b');
    }
    for (int i = 0; i < (int)strlen(input); i++) {
        od_putch(input[i]);
    }

    while (true) {
        Sleep(0);
        updateInput = false;
        if (od_get_input(&InputEvent, 25, GETIN_NORMAL) == FALSE) {
            od_sleep(0);
            continue;
        }
        if (InputEvent.EventType == EVENT_EXTENDED_KEY) {
            switch (InputEvent.chKeyPress)
            {
            case OD_KEY_DELETE:
                // Treat the same as Backspace
                if (strlen(input) > 0) {
                    input[strlen(input) - 1] = '\0';
                    updateInput = true;
                    key = 8;
                }
                break;
            }
        }
        else if (InputEvent.EventType == EVENT_CHARACTER) {
            key = InputEvent.chKeyPress;

            if (key == 13 || key == 10) {
                break;
            }
            else if (key == 8) { // backspace
                if (strlen(input) > 0) {
                    input[strlen(input) - 1] = '\0';
                    updateInput = true;
                }
            }
            else if (key >= chMin && key <= chMax) { // allowed characters
                // Add the keystroke to the input string...            
                if ((int)strlen(input) < nMaxLength-1) {
                    char tmpipt[80] = "";
                    _snprintf_s(tmpipt, sizeof(tmpipt), -1, "%s%c", input, key);
                    strcpy_s(input, nMaxLength, tmpipt);
                    updateInput = true;
                }
            }
        }
        if (updateInput) {
            if (key == 8) {              // Type the backspace...
                od_disp_str("\b \b");
            }
            else {            // Any other character simply gets displayed as typed...
                od_putch(key);
            }
        }
    }
    dispEmuPipe("|16", TRUE);
}

/**
 *  Forms a randomized default display name for the chatter.
 */
void defaultDisplayName() {
    char brackets[3] = "";
    srand(clock());
    user.chatterNameFgColor = (rand() % 13) + 2; // inclusive range of 2 to 14
    strncpy_s(brackets, sizeof(brackets), DEFAULT_BRACKETS[rand() % DEFAULT_BRACKETS_COUNT], 3);
    do { 
        user.chatterNamePrefixFgColor = (rand() % 13) + 2;
    } while (user.chatterNamePrefixFgColor == user.chatterNameFgColor);
    user.chatterNamePrefix = brackets[0];    
    _snprintf_s(user.chatterNameSuffix, sizeof(user.chatterNameSuffix), -1, "|%02d%c|16", user.chatterNamePrefixFgColor, brackets[1]);
}

void showPipeColors(int lo, int hi) {
    for (int i = lo; i <= hi; i++) {
        char c[15] = "";
        _snprintf_s(c, sizeof(c), -1, i < 17 ? "|%02d%02d " : "|00|%02d%02d ", i, i);
        dispEmuPipe(c, TRUE);
    }
}

/**
 *  Prompts the user to select a color within a range. 
 */
int colorPrompt(int lo, int hi) {
    bool validEntry = false;
    int pickedColor = -1;
    showPipeColors(lo, hi);
    while (!validEntry) {
        od_printf("``\r\n\r\nPick a color (%d-%d): ", lo, hi);        
        char ci[3]="";
        getInputString(ci, 3, '0', '9');
        pickedColor = atoi(ci);
        validEntry = (pickedColor >= lo && pickedColor <= hi);
    }
    return pickedColor;
}

/**
 *  Lets a user customize their chatter display name.
 */
int editDisplayName(char* quitToWhere) {
    bool doneEditing = false;
    int changeCount = 0;
    while (!doneEditing) {
        char prefixprev[10] = "";
        char nameprev[50] = "";
        _snprintf_s(prefixprev, sizeof(prefixprev), -1, "|%02d|%02d%c", user.chatterNamePrefixFgColor, user.chatterNamePrefixBgColor, user.chatterNamePrefix);
        _snprintf_s(nameprev, sizeof(nameprev), -1, "|%02d%s", user.chatterNameFgColor, user.chatterName);
        _snprintf_s(gDisplayChatterName, sizeof(gDisplayChatterName), -1, "|%02d|%02d%c|%02d|%02d%s%s", user.chatterNamePrefixFgColor, user.chatterNamePrefixBgColor, user.chatterNamePrefix, user.chatterNameFgColor, user.chatterNameBgColor, user.chatterName, user.chatterNameSuffix);

        od_clr_scr();

        od_printf("`bright white`Display Name (aka Nick) Settings for `bright cyan`%s``\r\n", user.chatterName);
        printDivider();
        od_printf("``\r\n");

        od_printf("``Preview: ");
        dispEmuPipe(gDisplayChatterName, TRUE);
        od_printf("\r\n");

        od_printf("``\r\n `bright magenta`P`bright white`) `white`Edit prefix`bright black`:           ``");
        dispEmuPipe(prefixprev, TRUE);
        od_printf("``\r\n `bright magenta`C`bright white`) `white`Edit name color`bright black`:       ``");
        dispEmuPipe(nameprev, TRUE);
        od_printf("``\r\n `bright magenta`S`bright white`) `white`Edit suffix`bright black`:           ``");
        dispEmuPipe(user.chatterNameSuffix, TRUE);

        od_printf("``\r\n\r\n");
        od_printf(" `cyan`R`bright white`) `white`Randomize!");
        od_printf("``\r\n\r\n");
        od_printf(" `bright green`Q`bright white`) `white`Quit to %s", quitToWhere);
        od_printf("``\r\n\r\n> ");

        switch (od_get_answer("PCSRQ")) {
        case 'P':
            od_printf("\r\n``Type a single, symbol character to use as your prefix (except `bright white`~``): ``\r\n > ");
            user.chatterNamePrefix = od_get_answer("!@#$%^&*()_+-=/*-+[]\\;',./{}|:<>?");
            od_printf("\r\n``Choose a `bright white`foreground color`` for this prefix: ``\r\n");
            user.chatterNamePrefixFgColor = colorPrompt(1, 15);
            od_printf("\r\n``Choose a `bright white`background color`` for this prefix: ``\r\n");
            user.chatterNamePrefixBgColor = colorPrompt(16, 23);
            changeCount = changeCount + 1;
            break;

        case 'C':
            od_printf("\r\n``Choose a `bright white`foreground color`` for your username: ``\r\n");
            user.chatterNameFgColor = colorPrompt(1, 15);
            od_printf("\r\n``Choose a `bright white`background color`` for your username: ``\r\n");
            user.chatterNameBgColor = colorPrompt(16, 23);
            changeCount = changeCount + 1;
            break;

        case 'S':
            od_printf("`bright white`Suffix``\r\n\r\n");
            od_printf("Enter a suffix to add to your username:\r\n\r\n `bright black`(pipe colors allowed)\r\n\r\n");
            showPipeColors(1, 23);
            od_printf("\r\n\r\n`bright white`> ");
            getInputString(user.chatterNameSuffix, 30, 32, 127);
            changeCount = changeCount + 1;
            break;

        case 'R':
            defaultDisplayName();
            changeCount = changeCount + 1;
            break;

        case 'Q':
            doneEditing = true;
            break;
        }
    }
    return changeCount;
}

int getThemes(char*** themeList) {
    int count = 0;
    char themeFiles[1000] = "";
#if defined(WIN32) || defined(_MSC_VER) 
    WIN32_FIND_DATA fdFile;
    HANDLE hFind = NULL;
    if ((hFind = FindFirstFile("themes\\*.ans", &fdFile)) == INVALID_HANDLE_VALUE) {
        od_printf("Path not found: [%s]\r\n", "themes");
        doPause();
        return 0;
    }
    do {
        if (count == 0) {
            strcpy_s(themeFiles, sizeof(themeFiles), fdFile.cFileName);
        }
        else {
            strcat_s(themeFiles, sizeof(themeFiles), "|");
            strcat_s(themeFiles, sizeof(themeFiles), fdFile.cFileName);
        }
        count = count + 1;
    } while (FindNextFile(hFind, &fdFile));
    FindClose(hFind);
#else
    DIR* d;
    struct dirent* dir;
    d = opendir("themes");
    if (d) {
        while ((dir = readdir(d)) != NULL) {
            if (strstr(dir->d_name, ".ans") == NULL) {
                continue;
            }
            if (count == 0) {
                strcpy_s(themeFiles, sizeof(themeFiles), dir->d_name);
            }
            else {
                strcat_s(themeFiles, sizeof(themeFiles), "|");
                strcat_s(themeFiles, sizeof(themeFiles), dir->d_name);
            }
            count = count + 1;
        }
    }
    else {
        od_printf("Path not found: [%s]\r\n", "themes");
        doPause();
        return 0;
    }
#endif
    count = split(themeFiles, '|', themeList);
    return count;
}

void pickTheme(char* pickedTheme) {
    bool validEntry = false;
    int pickedOption = -1;
    char** themeList;
    int count = getThemes(&themeList);
    if (count == 0) {
        return;
    }
    qsort(themeList, count, sizeof(char*), compareStringsIgnoreCase);
    for (int i = 0; i < count; i++) {
        char line[200] = "";
        if (i + 2 < count) {
            _snprintf_s(line, sizeof(line), -1, "``%2d`bright black`: `bright white`%-20s ``%2d`bright black`: `bright white`%-20s ``%2d`bright black`: `bright white`%-20s", i + 1, themeList[i], i + 2, themeList[i + 1], i + 3, themeList[i + 2]);
            i = i + 2;
        }
        else if (i + 1 < count) {
            _snprintf_s(line, sizeof(line), -1, "``%2d`bright black`: `bright white`%-20s ``%2d`bright black`: `bright white`%-20s", i + 1, themeList[i], i + 2, themeList[i + 1]);
            i = i + 1;
        }
        else {
            _snprintf_s(line, sizeof(line), -1, "``%2d`bright black`: `bright white`%s", i + 1, themeList[i]);
        }
        lstr(line);
        removeSubstr(line, ".ans");
        od_printf("%s``\r\n", line);
    }
    od_printf("``%2d`bright black`: `bright white`%s", count + 1, "DYNAMIC");

    while (!validEntry) {
        od_printf("``\r\n\r\nPick a theme (%d-%d): ", 1, count+1);
        char ci[3]="";
        getInputString(ci, 3, '0', '9');
        pickedOption = atoi(ci);
        validEntry = (pickedOption >= 1 && pickedOption <= count+1);
    }
    if (pickedOption <= count) {
        strcpy_s(pickedTheme, 20, themeList[pickedOption - 1]);
    }
    else {
        pickedOption = -1;
        validEntry = false;
        od_printf("\r\nDynamic themes span the width of the terminal automatically.\r\n");
        for (int i = 0; i <= 7; i++) {
            od_printf("``%2d`bright black`: `%s`%s", i, i==0 ? "bright black" : CURSOR_COLORS[i], CURSOR_COLORS[i]);
        }
        while (!validEntry) {
            od_printf("``\r\n\r\nPick a color (%d-%d): ", 0, 7);
            char ci[3] = "";
            getInputString(ci, 3, '0', '9');
            pickedOption = atoi(ci);
            validEntry = (pickedOption >= 0 && pickedOption <= 7);
        }
        _snprintf_s(pickedTheme, 20, -1, "*%s", CURSOR_COLORS[pickedOption]);
    }
    freeSplitResult(themeList, count);
}

void loadTheme() {

    // draw a "dynamic" theme using just colors spanning the terminal width
    if (user.theme[0] == '*') {

        int backcolor = 1;
        char backcolorStr[5] = "|17";
        char forecolorStr[5] = "|07";
        for (int i = 0; i <= 7; i++) {
            if (_stricmp(CURSOR_COLORS[i], user.theme + 1) == 0) {
                _snprintf_s(forecolorStr, sizeof(forecolorStr), -1, "|%02d", i + 8);
                _snprintf_s(backcolorStr, sizeof(backcolorStr), -1, "|%02d", i + 16);
                backcolor = i;
                break;
            }
        }     

        strcpy_s(gTopicFg1, sizeof(gTopicFg1), TOPIC_FG_DEFAULT_1);
        strcpy_s(gTopicFg2, sizeof(gTopicFg2), TOPIC_FG_DEFAULT_2);
        strcpy_s(gTopicFg3, sizeof(gTopicFg3), TOPIC_FG_DEFAULT_3);
        strcpy_s(gUserCountFg, sizeof(gUserCountFg), USERCOUNT_FG_DEFAULT);
        strcpy_s(gLatencyFg, sizeof(gLatencyFg), LATENCY_FG_DEFAULT);
        strcpy_s(gMentionsFg, sizeof(gMentionsFg), MENTIONS_FG_DEFAULT);
        strcpy_s(gBufferFg1, sizeof(gBufferFg1), BUFFER_FG_DEFAULT_1);
        strcpy_s(gBufferFg2, sizeof(gBufferFg2), BUFFER_FG_DEFAULT_2);

        int line1span = ((int)od_control.user_screenwidth) - 12 < 1 ? 1 : ((int)od_control.user_screenwidth) - 12;
        char* fg = pipeToAnsi(forecolorStr);;
        char* bg = pipeToAnsi(backcolorStr);

        _snprintf_s(gStatusThemeLine1, sizeof(gStatusThemeLine1), -1, "%s%suMRC %*s/help \x1b[40m", fg, bg, line1span, " ");

        if (od_control.user_screenwidth > 125) {
            _snprintf_s(gStatusThemeLine2, sizeof(gStatusThemeLine2), -1, "%s%s     %-*s\x1b[40m", fg, bg, ((int)od_control.user_screenwidth) - 5, "Users:          Latency:            Mentions:         Buffer:             Activity:         BBSes:          Rooms:");
        }
        else if (od_control.user_screenwidth > 109) {
            _snprintf_s(gStatusThemeLine2, sizeof(gStatusThemeLine2), -1, "%s%s     %-*s\x1b[40m", fg, bg, ((int)od_control.user_screenwidth) - 5, "Users:          Latency:            Mentions:         Buffer:             Activity:         BBSes:");
        }
        else if (od_control.user_screenwidth > 93) {
            _snprintf_s(gStatusThemeLine2, sizeof(gStatusThemeLine2), -1, "%s%s     %-*s\x1b[40m", fg, bg, ((int)od_control.user_screenwidth) - 5, "Users:          Latency:            Mentions:         Buffer:             Activity:");
        }
        else {
            _snprintf_s(gStatusThemeLine2, sizeof(gStatusThemeLine2), -1, "%s%s     %-*s\x1b[40m", fg, bg, ((int)od_control.user_screenwidth) - 5, "Users:          Latency:            Mentions:         Buffer:");
        }

        free(fg);
        free(bg);

        strcpy_s(gTopicBg1, sizeof(gTopicBg1), CURSOR_COLORS[backcolor]);
        strcpy_s(gTopicBg2, sizeof(gTopicBg2), CURSOR_COLORS[backcolor]);
        strcpy_s(gTopicBg3, sizeof(gTopicBg3), CURSOR_COLORS[backcolor]);
        strcpy_s(gUserCountBg, sizeof(gUserCountBg), CURSOR_COLORS[backcolor]);
        strcpy_s(gLatencyBg, sizeof(gLatencyBg), CURSOR_COLORS[backcolor]);
        strcpy_s(gMentionsBg, sizeof(gMentionsBg), CURSOR_COLORS[backcolor]);
        strcpy_s(gBufferBg1, sizeof(gBufferBg1), CURSOR_COLORS[backcolor]);
        strcpy_s(gBufferBg2, sizeof(gBufferBg2), CURSOR_COLORS[backcolor]);

        return;
    }

    char themePath[30] = "";
    FILE* extFile;
    _snprintf_s(themePath, sizeof(themePath), -1, "themes%c%s", PATH_SEP, user.theme);
#if defined(WIN32) || defined(_MSC_VER)
    fopen_s(&extFile, themePath, "r");
#else
    extFile = fopen(themePath, "r");
#endif
    int lineCount = 0;
    if (extFile != NULL) {
        // Reinitialize all colors to default values
        strcpy_s(gTopicFg1, sizeof(gTopicFg1), TOPIC_FG_DEFAULT_1);
        strcpy_s(gTopicBg1, sizeof(gTopicBg1), TOPIC_BG_DEFAULT_1);
        strcpy_s(gTopicFg2, sizeof(gTopicFg2), TOPIC_FG_DEFAULT_2);
        strcpy_s(gTopicBg2, sizeof(gTopicBg2), TOPIC_BG_DEFAULT_2);
        strcpy_s(gTopicFg3, sizeof(gTopicFg3), TOPIC_FG_DEFAULT_3);
        strcpy_s(gTopicBg3, sizeof(gTopicBg3), TOPIC_BG_DEFAULT_3);
        strcpy_s(gUserCountFg, sizeof(gUserCountFg), USERCOUNT_FG_DEFAULT);
        strcpy_s(gUserCountBg, sizeof(gUserCountBg), USERCOUNT_BG_DEFAULT);
        strcpy_s(gLatencyFg, sizeof(gLatencyFg), LATENCY_FG_DEFAULT);
        strcpy_s(gLatencyBg, sizeof(gLatencyBg), LATENCY_BG_DEFAULT);
        strcpy_s(gMentionsFg, sizeof(gMentionsFg), MENTIONS_FG_DEFAULT);
        strcpy_s(gMentionsBg, sizeof(gMentionsBg), MENTIONS_BG_DEFAULT);
        strcpy_s(gBufferFg1, sizeof(gBufferFg1), BUFFER_FG_DEFAULT_1);
        strcpy_s(gBufferBg1, sizeof(gBufferBg1), BUFFER_BG_DEFAULT_1);
        strcpy_s(gBufferFg2, sizeof(gBufferFg2), BUFFER_FG_DEFAULT_2);
        strcpy_s(gBufferBg2, sizeof(gBufferBg2), BUFFER_BG_DEFAULT_2);
        char line[400] = "";
        while (fgets(line, sizeof(line), extFile)) {
            if (lineCount == 0) {
                // strip out the CRs and LFs... in case someone uses a file with just one or the other...
                strcpy_s(gStatusThemeLine1, sizeof(gStatusThemeLine1), line);
                removeChar(gStatusThemeLine1, '\n');
                removeChar(gStatusThemeLine1, '\r');
            }
            else if (lineCount == 1) {
                strcpy_s(gStatusThemeLine2, sizeof(gStatusThemeLine2), line);
                removeChar(gStatusThemeLine2, '\n');
                removeChar(gStatusThemeLine2, '\r');
            }
            else if (lineCount > 1) {
                if (strlen(line) == 0) {
                    continue;
                }
                if (line[0] == ';') {
                    continue;
                }
                char colorname[20] = "";
                char colorvalue[20] = "";
                int tokencnt = 0;
                int spcidx = indexOfChar(line, ' ');
                char* token;
                char* context = NULL;
                token = strtok_s(line, " ", &context);
                while (token != NULL) {
                    if (tokencnt == 0) {
                        strncpy_s(colorname, sizeof(colorname), token, -1);
                    }
                    else if (tokencnt >= 1) {
                        removeNonAlphanumeric(token);
                        if ((strlen(token) + strlen(colorvalue)) < 20 ) {
                            strcat_s(colorvalue, sizeof(colorvalue), token);
                        }
                    }
                    tokencnt = tokencnt + 1;
                    token = strtok_s(NULL, " ", &context);
                    if (token != NULL && strlen(colorvalue) > 0) {
                        strcat_s(colorvalue, sizeof(colorvalue), " ");
                    }
                }

                if (_stricmp(colorname, "TopicFg1") == 0) {
                    strcpy_s(gTopicFg1, sizeof(gTopicFg1), colorvalue);
                }
                else if (_stricmp(colorname, "TopicBg1") == 0) {
                    strcpy_s(gTopicBg1, sizeof(gTopicBg1), colorvalue);
                }
                else if (_stricmp(colorname, "TopicFg2") == 0) {
                    strcpy_s(gTopicFg2, sizeof(gTopicFg2), colorvalue);
                }
                else if (_stricmp(colorname, "TopicBg2") == 0) {
                    strcpy_s(gTopicBg2, sizeof(gTopicBg2), colorvalue);
                }
                else if (_stricmp(colorname, "TopicFg3") == 0) {
                    strcpy_s(gTopicFg3, sizeof(gTopicFg3), colorvalue);
                }
                else if (_stricmp(colorname, "TopicBg3") == 0) {
                    strcpy_s(gTopicBg3, sizeof(gTopicBg3), colorvalue);
                }
                else if (_stricmp(colorname, "UserCountFg") == 0) {
                    strcpy_s(gUserCountFg, sizeof(gUserCountFg), colorvalue);
                }
                else if (_stricmp(colorname, "UserCountBg") == 0) {
                    strcpy_s(gUserCountBg, sizeof(gUserCountBg), colorvalue);
                }
                else if (_stricmp(colorname, "LatencyFg") == 0) {
                    strcpy_s(gLatencyFg, sizeof(gLatencyFg), colorvalue);
                }
                else if (_stricmp(colorname, "LatencyBg") == 0) {
                    strcpy_s(gLatencyBg, sizeof(gLatencyBg), colorvalue);
                }
                else if (_stricmp(colorname, "MentionsFg") == 0) {
                    strcpy_s(gMentionsFg, sizeof(gMentionsFg), colorvalue);
                }
                else if (_stricmp(colorname, "MentionsBg") == 0) {
                    strcpy_s(gMentionsBg, sizeof(gMentionsBg), colorvalue);
                }
                else if (_stricmp(colorname, "BufferFg1") == 0) {
                    strcpy_s(gBufferFg1, sizeof(gBufferFg1), colorvalue);
                }
                else if (_stricmp(colorname, "BufferBg1") == 0) {
                    strcpy_s(gBufferBg1, sizeof(gBufferBg1), colorvalue);
                }
                else if (_stricmp(colorname, "BufferFg2") == 0) {
                    strcpy_s(gBufferFg2, sizeof(gBufferFg2), colorvalue);
                }
                else if (_stricmp(colorname, "BufferBg2") == 0) {
                    strcpy_s(gBufferBg2, sizeof(gBufferBg2), colorvalue);
                }
            }
            lineCount = lineCount + 1;
        }
        fclose(extFile);
    }
}

/**
 *  Updates the Room and Topic strings in the top line of the status bar
 */
void updateRoomTopic() {
    if (gIsChatPaused) {
        return;
    }
    char displayableTopic[65] = "";
    strncpy_s(displayableTopic, 65 - (strlen(gRoom) + 2), gTopic, -1);
    od_set_cursor(od_control.user_screen_length - 2, 6); 
    od_printf("`%s %s`#`%s %s`%s`%s %s`:`%s %s`%s ", 
        gTopicFg2, gTopicBg2, 
        gTopicFg1, gTopicBg1, 
        gRoom, 
        gTopicFg3, gTopicBg3, 
        gTopicFg1, gTopicBg1, 
        displayableTopic);
}

/**
 *  Updates the number of users in the second line of the status bar
 */
void updateUserCount() {
    od_set_cursor(od_control.user_screen_length - 1, 13);
    od_printf("`%s %s`%-3d``", gUserCountFg, gUserCountBg, gChatterCount);
}

/**
 *  Updates the Latency in the second line of the status bar.
 */
void updateLatency() {
    int ltcy = atoi(gLatency);
    if (ltcy > 999) {
        strcpy_s(gLatency, sizeof(gLatency), ">999");
    }
    od_set_cursor(od_control.user_screen_length - 1, 31);
    od_printf(        
        "`%s %s`%-4s``", 
        ltcy > 400 ? "bright red" : (
        ltcy > 200 ? "bright yellow" : ( 
        gLatencyFg)), gLatencyBg, 
        strlen(gLatency) > 0 ? gLatency : "--");
}

/**
 *  Updates the mention counter in the second line of the status bar
 */
void updateMentions() {
    od_set_cursor(od_control.user_screen_length - 1, 52);
    od_printf("`%s %s`%-4d``", gMentionsFg, gMentionsBg, gMentionCount);
}

/**
 *  Updates the input buffer (000/140) in the second line of the status bar
 */
void updateBuffer(int typed) {
    od_set_cursor(od_control.user_screen_length - 1, 68);
    od_printf(
        "`%s %s`%03d`%s %s`/`%s %s`%03d``"
        , typed > MSG_LEN ? "bright yellow" : (typed >= (MSG_LEN - 6) ? "bright red" : (typed >= (MSG_LEN - 21) ? "bright yellow" : gBufferFg1))
        , gBufferBg1        
        , typed
        , gBufferFg2
        , gBufferBg2
        , typed < MSG_LEN ? gBufferFg1 : "bright red"
        , gBufferBg1        
        , (typed < MSG_LEN ? MSG_LEN : MSG_LEN_EXT) - 1);
}

void updateServerStats() {
    if (od_control.user_screenwidth > 93) {
        od_set_cursor(od_control.user_screen_length - 1, 90);
        od_printf("`%s %s`", gUserCountFg, gUserCountBg);
        od_disp_emu(ACTIVITY[gActivity], TRUE);
    }
    if (od_control.user_screenwidth > 109) {
        od_set_cursor(od_control.user_screen_length - 1, 105);
        od_printf("`%s %s`%3d``", gUserCountFg, gUserCountBg, gBBSes);
    }
    if (od_control.user_screenwidth > 125) {
        od_set_cursor(od_control.user_screen_length - 1, 121);
        od_printf("`%s %s`%3d``", gUserCountFg, gUserCountBg, gRooms);
    }
}

/**
 * Writes str to the screen via od_disp_emu(), but limits the VISIBLE
 * portion of the string to at most (user_screenwidth - 1) characters,
 * without ever cutting an ANSI escape sequence in half. Escape sequences
 * don't count toward the visible-character budget -- this is the ANSI
 * equivalent of how strLenWithoutPipecodes()/pipeToAnsi() already treat
 * |NN pipe codes elsewhere in this file, just operating on raw
 * \x1b[...X CSI sequences instead of pipe placeholders.
 *
 * If truncation lands right at the start of an escape sequence, that
 * sequence is still included in full (rather than dropped) -- this
 * avoids leaving a color code half-applied right at the cut point.
 */
void dispEmuLimitedW(char* str, BOOL immediate, int maxVisible) {
    if (maxVisible < 0) {
        maxVisible = 0;
    }

    int visibleCount = 0;
    int i = 0;
    int len = (int)strlen(str);
    int cutPoint = len; // no truncation needed, by default

    while (i < len) {
        if (str[i] == '\x1b' && i + 1 < len && str[i + 1] == '[') {
            // Skip the whole CSI escape sequence -- doesn't count toward
            // the visible budget, and must never be split partway through.
            int j = i + 2;
            while (j < len && !isalpha((unsigned char)str[j])) {
                j++;
            }
            if (j < len) {
                j++; // include the terminating letter itself
            }
            i = j;
            continue;
        }
        if (visibleCount == maxVisible) {
            cutPoint = i;
            break;
        }
        visibleCount++;
        i++;
    }

    if (cutPoint >= len) {
        od_disp_emu(str, immediate);
        return;
    }

    // Heap buffer rather than a fixed array: pipe-code lines converted to ANSI
    // can be longer than any fixed size we'd pick, and strncpy_s() with a count
    // larger than the destination is fatal under the Windows CRT.
    char* truncated = malloc((size_t)cutPoint + 1);
    if (truncated == NULL) {
        return;
    }
    memcpy(truncated, str, (size_t)cutPoint);
    truncated[cutPoint] = '\0';
    od_disp_emu(truncated, immediate);
    free(truncated);

    // The text past the cut is dropped, but its color changes must still be sent:
    // the next row (a wrapped continuation line) continues in whatever color this
    // line ended in, which may have been set inside the part we cut off.
    char* sgr = malloc(strlen(str + cutPoint) + 1);
    if (sgr != NULL) {
        size_t n = 0;
        for (const char* pc = str + cutPoint; *pc != '\0'; pc++) {
            if (*pc == '\x1b' && *(pc + 1) == '[') {
                const char* q = pc + 2;
                while (*q != '\0' && !isalpha((unsigned char)*q)) {
                    q++;
                }
                if (*q == '\0') {
                    break;
                }
                if (*q == 'm') { // only color/attribute sequences
                    memcpy(sgr + n, pc, (size_t)(q - pc) + 1);
                    n += (size_t)(q - pc) + 1;
                }
                pc = q;
            }
        }
        sgr[n] = '\0';
        if (n > 0) {
            od_disp_emu(sgr, immediate);
        }
        free(sgr);
    }
}

/**
 * Same as dispEmuLimitedW(), using the full terminal width (minus one column).
 */
void dispEmuLimited(char* str, BOOL immediate) {
    dispEmuLimitedW(str, immediate, ((int)od_control.user_screenwidth) - 1);
}

/**
 * Like dispEmuPipe(), but clips the visible text to maxVisible characters.
 */
void dispEmuPipeLimited(char* str, BOOL immediate, int maxVisible) {
    char* ansi = pipeToAnsi(str);
    dispEmuLimitedW(ansi, immediate, maxVisible);
    free(ansi);
}

void drawStatusBar() {
    od_set_cursor(od_control.user_screen_length - 2, 1);
    od_clr_line();
	dispEmuLimited(gStatusThemeLine1, TRUE);
	od_set_cursor(od_control.user_screen_length - 1, 1);
    od_clr_line();
	dispEmuLimited(gStatusThemeLine2, TRUE);	

    // Line #1: Room & topic
    updateRoomTopic();
   
     // Line #2: Users, Latency, Mentions, and Input Buffer
    updateUserCount();
    updateLatency();
    updateMentions();
    updateBuffer(0);
    updateServerStats();
}

/**
 * Width, in columns, of the area the chat text is allowed to use. This is the
 * full terminal width unless the nick list sidebar is showing, in which case
 * the sidebar's columns are reserved for it. The status bar and the input
 * line always use the full width.
 */
int chatWidth() {
    int w = (int)od_control.user_screenwidth;
    if (gNickListVisible) {
        w = w - NICKLIST_WIDTH;
    }
    return w;
}

/**
 * Blanks one row of the chat area. Without the sidebar that's the whole row;
 * with it, only the columns the chat text may use, so the sidebar is left alone.
 */
void clearChatRow(int row) {
    od_set_cursor(row, 1);
    if (!gNickListVisible) {
        od_clr_line();
        return;
    }
    char blanks[256] = "";
    int w = chatWidth();
    if (w > 255) {
        w = 255;
    }
    if (w < 0) {
        w = 0;
    }
    memset(blanks, ' ', (size_t)w);
    blanks[w] = '\0';
    od_disp_str(blanks);
    od_set_cursor(row, 1);
}

/**
 * Erases the columns the sidebar occupies (used when hiding it).
 */
void blankNickListArea() {
    int rows = ((int)od_control.user_screen_length) - 3; // same rows as the chat area
    int x0 = ((int)od_control.user_screenwidth) - NICKLIST_WIDTH + 1;
    if (rows < 1 || x0 < 1) {
        return;
    }
    char blanks[NICKLIST_WIDTH + 1] = "";
    memset(blanks, ' ', NICKLIST_WIDTH - 1); // stop short of the last column
    blanks[NICKLIST_WIDTH - 1] = '\0';
    dispEmuPipe("|07|16", TRUE);
    for (int r = 1; r <= rows; r++) {
        od_set_cursor(r, x0);
        od_disp_str(blanks);
    }
}

/**
 * Draws the nick list sidebar down the right-hand side of the chat area,
 * from the current USERLIST roster and the current scroll position. Does
 * nothing if the sidebar is hidden. Like everything else that draws, this
 * must only be called from the main (input) thread; the incoming-message
 * thread just sets gNickListChanged.
 *
 * Layout (x0 = first sidebar column; the last screen column is left empty):
 *   row 1        : header with the user count
 *   rows 2..end  : one name per row, own name highlighted
 *   separator    : a vertical line in column x0, which doubles as the
 *                  "more above" / "more below" indicator on the first/last row
 */
void drawNickList() {
    if (!gNickListVisible) {
        return;
    }
    const int rows = ((int)od_control.user_screen_length) - 3;
    const int screenW = (int)od_control.user_screenwidth;
    if (rows < 3 || screenW < NICKLIST_WIDTH + 20) {
        return;
    }
    const int x0 = screenW - NICKLIST_WIDTH + 1;
    const int textWidth = NICKLIST_WIDTH - 3;
    int visible = rows - 1; // row 1 is the header
    if (visible > NICKLIST_MAX_ROWS) {
        visible = NICKLIST_MAX_ROWS;
    }

    // Copy just the slice we need while holding the lock, then draw after
    // releasing it; the roster gets swapped out by the incoming thread.
    char names[NICKLIST_MAX_ROWS][32];
    int total = 0;
    int count = 0;
    EnterCriticalSection(&gChattersLock);
    total = gChatterCount;
    int maxScroll = (total > visible) ? (total - visible) : 0;
    if (gNickListScroll > maxScroll) {
        gNickListScroll = maxScroll;
    }
    if (gNickListScroll < 0) {
        gNickListScroll = 0;
    }
    count = total - gNickListScroll;
    if (count > visible) {
        count = visible;
    }
    for (int i = 0; i < count; i++) {
        strncpy_s(names[i], sizeof(names[i]), gChattersInRoom[gNickListScroll + i], -1);
        for (char* c = names[i]; *c != '\0'; c++) { // names come off the wire; never draw control characters
            if ((unsigned char)*c < 32 || (unsigned char)*c > 126) {
                *c = '?';
            }
        }
    }
    LeaveCriticalSection(&gChattersLock);

    const bool moreAbove = gNickListScroll > 0;
    const bool moreBelow = (gNickListScroll + count) < total;

    // Header
    char hdr[64] = "";
    _snprintf_s(hdr, sizeof(hdr), -1, "|15Users |08(|07%d|08)", total);
    int hdrPad = textWidth - strLenWithoutPipecodes(hdr);
    if (hdrPad < 0) {
        hdrPad = 0;
    }
    char pad[NICKLIST_WIDTH + 1] = "";
    memset(pad, ' ', (size_t)hdrPad);
    pad[hdrPad] = '\0';
    od_set_cursor(1, x0);
    dispEmuPipe(moreAbove ? ((_stricmp(PLATFORM, "Windows") != 0 && od_control.od_force_local) ? "|11|16^" : "|11|16\030") : "|08|16\263", TRUE);
    od_disp_str(" ");
    dispEmuPipe(hdr, TRUE);
    dispEmuPipe("|07|16", TRUE);
    od_disp_str(pad);

    // Names
    for (int r = 0; r < visible; r++) {
        od_set_cursor(r + 2, x0);
        dispEmuPipe((r == visible - 1 && moreBelow) ? ((_stricmp(PLATFORM, "Windows") != 0 && od_control.od_force_local) ? "|11|16v" : "|11|16\031") : "|08|16\263", TRUE);
        char cell[64] = "";
        if (r < count) {
            bool isMe = _stricmp(names[r], user.chatterName) == 0;
            dispEmuPipe(isMe ? "|15|16" : "|07|16", TRUE);
            _snprintf_s(cell, sizeof(cell), -1, " %-*.*s", textWidth, textWidth, names[r]);
        }
        else {
            dispEmuPipe("|07|16", TRUE);
            _snprintf_s(cell, sizeof(cell), -1, " %-*s", textWidth, "");
        }
        od_disp_str(cell);
    }
}

/**
 * Scrolls the nick list by delta names (negative = up) and redraws it.
 */
void scrollNickList(int delta) {
    if (!gNickListVisible) {
        return;
    }
    gNickListScroll = gNickListScroll + delta; // drawNickList() clamps to the valid range
    drawNickList();
}

/**
 *  Lets the user modify settings
 */
void enterChatterSettings(char* quitToWhere) {
    bool changesMade = false;
    bool exit = false;
    char pickedTheme[20] = "";

    // failsafe in case a user hasn't picked a theme
    if (strlen(user.theme) == 0) {
        strcpy_s(user.theme, sizeof(user.theme), "default.ans");
    } 
    loadTheme();

    while (!exit) {
        od_clr_scr();
        drawStatusBar();
        od_set_cursor(od_control.user_screen_length - 2, 6);

        od_printf("`%s %s`#`%s %s`%s`%s %s`:`%s %s`%s %s",
            gTopicFg2, gTopicBg2,
            gTopicFg1, gTopicBg1,
            strlen(gRoom) > 0 ? gRoom : user.defaultRoom,
            gTopicFg3, gTopicBg3,
            gTopicFg1, gTopicBg1,
            "Theme Preview of", user.theme);

        od_set_cursor(1, 1);
        od_printf("`bright white`Chatter Settings``\r\n");
        printDivider();
        od_printf("``\r\n");

        od_printf(" `bright magenta`1`bright white`) `white`Display name:  ");
        dispEmuPipe(gDisplayChatterName, TRUE);
        od_printf("``\r\n");

        od_printf(" `bright magenta`2`bright white`) `white`Default room:  `bright white`%s\r\n", user.defaultRoom);
        od_printf(" `bright magenta`3`bright white`) `white`Text color:    ");
        char sampletext[80] = "";
        _snprintf_s(sampletext, sizeof(sampletext), -1, "|%02dSample text using color #%d...", user.textColor, user.textColor);
        dispEmuPipe(sampletext, TRUE);
        od_printf("``\r\n");

        od_printf(" `bright magenta`4`bright white`) `white`Chat sounds:   %s\r\n", user.chatSounds ? "`bright white`ON" : "`bright black`OFF");

        od_printf(" `bright magenta`5`bright white`) `white`Join message:  ");
        dispEmuPipe(user.joinMessage, TRUE);
        od_printf("``\r\n");

        od_printf(" `bright magenta`6`bright white`) `white`Exit message:  ");
        dispEmuPipe(user.exitMessage, TRUE);
        od_printf("``\r\n");

        od_printf(" `bright magenta`7`bright white`) `white`Theme:         `bright white`%s\r\n", user.theme);

        od_printf(" `bright magenta`8`bright white`) `white`Show nicks:    %s\r\n", user.showNicks ? "`bright white`ON" : "`bright black`OFF");

        od_printf("``\r\n");
        od_printf(" `bright green`Q`bright white`) `white`Quit to %s", quitToWhere);
        od_printf("``\r\n\r\n> ");

        switch (od_get_answer("12345678Q")) {
        case '1':
            if (editDisplayName("settings menu") > 0) {
                changesMade = true;
            }
            break;

        case '2':
            od_clr_scr();
            od_printf("`bright white`Default Room``\r\n\r\n");
            od_printf("Enter a new default room (suggestions: `bright green`lobby, `bright magenta` ddial``)\r\n\r\n`bright white`> ");
            getInputString(user.defaultRoom, 30, 32, 127);
            if (strlen(user.defaultRoom) == 0) {
                strcpy_s(user.defaultRoom, sizeof(user.defaultRoom), DEFAULT_ROOM);
            }
            removeChar(user.defaultRoom, '#');       // no #
            replaceChar(user.defaultRoom, ' ', '_'); // Single word
            stripPipeCodes(user.defaultRoom);        // No pipe codes
            changesMade = true;
            break;

        case '3':
            od_clr_scr();
            od_printf("`bright white`Text Color``\r\n\r\n");
            user.textColor = colorPrompt(1, 15);
            changesMade = true;
            break;

        case '4':
            user.chatSounds = !user.chatSounds;
            changesMade = true;
            od_printf("`bright white`Chat sounds are now `bright yellow`%s``", user.chatSounds ? "ON" : "OFF");
            doPause();
            break;

        case '5':
            od_clr_scr();
            od_printf("`bright white`Join Message``\r\n\r\n");
            od_printf("Enter a message you'd like to announce you when you JOIN chat:\r\n\r\n `bright black`(pipe colors allowed)\r\n\r\n");
            showPipeColors(1, 23);
            od_printf("\r\n\r\n`bright white`> ");
            getInputString(user.joinMessage, 50, 32, 127);
            if (strlen(user.joinMessage) == 0) {
                _snprintf_s(user.joinMessage, sizeof(user.joinMessage), -1, DEFAULT_JOIN_MSG, user.chatterName);
            }
            changesMade = true;
            break;

        case '6':
            od_clr_scr();
            od_printf("`bright white`Exit Message``\r\n\r\n");
            od_printf("Enter a message you'd like to announce you when you EXIT chat:\r\n\r\n `bright black`(pipe colors allowed)\r\n\r\n");
            showPipeColors(1, 23);
            od_printf("\r\n\r\n`bright white`> ");
            getInputString(user.exitMessage, 50, 32, 127);
            if (strlen(user.exitMessage) == 0) {
                _snprintf_s(user.exitMessage, sizeof(user.exitMessage), -1, DEFAULT_EXIT_MSG, user.chatterName);
            }
            changesMade = true;
            break;

        case '7':
            od_clr_scr();
            pickTheme(pickedTheme);
            strcpy_s(user.theme, sizeof(user.theme), pickedTheme);
            changesMade = true;
            loadTheme();
            break;

        case '8':
            user.showNicks = !user.showNicks;
            gNickListVisible = user.showNicks;
            changesMade = true;
            od_printf("`bright white`Nick list is now `bright yellow`%s``", user.showNicks ? "ON" : "OFF");
            doPause();
            break;

        case 'Q':
            exit = true;
            break;
        }
    }
    if (changesMade) {
        saveUser(&user, gUserDataFile);
        od_printf("\r\n`bright white`Changes saved!``");
        doPause();
    }
}

#if !defined(WIN32) && !defined(_MSC_VER)
int WSAGetLastError() {
    return errno;
}
#endif

/**
 *  Sends a command packet over the bridge
 */
bool sendCmdPacket(SOCKET* sock, char* cmd, char* cmdArg) {
    int iResult;
    char cmdstr[MSG_LEN] = "";
    char packet[PACKET_LEN] = "";
    if (strlen(cmdArg) > 0) {
        _snprintf_s(cmdstr, MSG_LEN, -1, strchr(cmd, ':') ? "%s%s" : "%s %s", cmd, cmdArg);
    }
    else {
        strcpy_s(cmdstr, MSG_LEN, cmd);
    }
    char* tmppkt = createPacket(user.chatterName, gFromSite, gRoom, "SERVER", "", "", cmdstr);
    strcpy_s(packet, PACKET_LEN, tmppkt);
    free(tmppkt);
    iResult = send(*sock, packet, (int)strlen(packet), 0);
    if (iResult == SOCKET_ERROR) {
        char logstring[1024] = "";
        _snprintf_s(logstring, sizeof(logstring), -1, "sendCmdPacket failed with error: %d", WSAGetLastError());
        writeToLog(logstring, PROGRAM, od_control.user_handle);
    }
    return (iResult != SOCKET_ERROR);
}

/**
 *  Sends a CTCP command over the bridge
 */
bool sendCtcpPacket(SOCKET* sock, char* target, char* p, char* data) {
    int iResult;
    char ctcpstr[MSG_LEN] = "";
    char packet[PACKET_LEN] = "";
    _snprintf_s(ctcpstr, MSG_LEN, -1, "%s %s %s", p, user.chatterName, data);
    char* tmppkt = createPacket(user.chatterName, gFromSite, CTCP_ROOM, target, "", CTCP_ROOM, ctcpstr);
    strcpy_s(packet, PACKET_LEN, tmppkt);
    free(tmppkt);

    // wait a beat if querying oneself or the room, to prevent "Message flooding"
    if (_stricmp(user.chatterName, target) == 0 || strlen(target)==0) {
        od_sleep(400);
    }

    iResult = send(*sock, packet, (int)strlen(packet), 0);
    if (iResult == SOCKET_ERROR) {
        char logstring[1024] = "";
        _snprintf_s(logstring, sizeof(logstring), -1, "sendCtcpPacket failed with error: %d", WSAGetLastError());
        writeToLog(logstring, PROGRAM, od_control.user_handle);
    }
    return (iResult != SOCKET_ERROR);
}

/**
 *  Sends a Message packet over the bridge
 */
bool sendMsgPacket(SOCKET* sock, char* toUser, char* msgExt, char* toRoom, char* body) {
    int iResult;
    char packet[PACKET_LEN] = "";
    char* tmppkt = createPacket(user.chatterName, gFromSite, gRoom, toUser, msgExt, toRoom, body);
    strcpy_s(packet, PACKET_LEN, tmppkt);
    free(tmppkt);
    iResult = send(*sock, packet, (int)strlen(packet), 0);
    if (iResult == SOCKET_ERROR) {
        char logstring[1024] = "";
        _snprintf_s(logstring, sizeof(logstring), -1, "sendMsgPacket failed with error: %d", WSAGetLastError());
        writeToLog(logstring, PROGRAM, od_control.user_handle);
    }
    return (iResult != SOCKET_ERROR);
}

/**
 * Sends a chat message, splitting it across as many packets as needed so
 * no single packet's body exceeds the protocol's MessageBody limit
 * (MSG_LEN-1 characters). prefix (decorative pipe codes / "* (DirectMsg)"
 * framing, etc.) is re-prepended to every chunk, not just the first.
 * Chunks break on a space where possible, so a word is never split across
 * two packets -- only a single word too long to fit in one packet at all
 * gets hard-cut, the same fallback the screen word-wrap uses.
 */
void sendChatMessage(char* toUser, char* msgExt, char* toRoom, const char* prefix, char* bodyText) {
    size_t maxBodyPerChunk = MSG_LEN - 1; // message text always gets the full 140 chars, regardless of prefix length
    size_t total = strlen(bodyText);
    size_t offset = 0;
    do {
        size_t remaining = total - offset;
        size_t take = (remaining < maxBodyPerChunk) ? remaining : maxBodyPerChunk;

        if (take != remaining) {
            // Look for the last space within the window so we break between
            // words rather than mid-word.
            size_t breakAt = take;
            while (breakAt > 0 && bodyText[offset + breakAt - 1] != ' ') {
                breakAt--;
            }
            if (breakAt > 0) {
                take = breakAt - 1; // exclude the space itself from this chunk
            }
            // else: no space anywhere in the window -- fall through and hard-cut.
        }

        char bodyPart[MSG_LEN] = "";
        char chunk[PACKET_LEN] = "";   // prefix + up to 140 chars can exceed MSG_LEN, so this needs the bigger buffer
        strncpy_s(bodyPart, sizeof(bodyPart), bodyText + offset, take);
        _snprintf_s(chunk, sizeof(chunk), -1, "%s%s", prefix, bodyPart);
        sendMsgPacket(&mrcSock, toUser, msgExt, toRoom, chunk);

        offset += take;
        while (offset < total && bodyText[offset] == ' ') {
            offset++;
        }
        if (offset < total) od_sleep(750);
    } while (offset < total);
}

void resetInputLine() {
    updateBuffer(0);
    od_set_cursor(od_control.user_screen_length, 1);
    od_clr_line();
    for (int i = 1; i < od_control.user_screenwidth - 1; i++) {
        od_printf("`bright black`\372");
    }
    od_set_cursor(od_control.user_screen_length, 1);
}

void scrollToScrollbackSection(char** scrollLines, int start, int end, int height) {
    int row = 1;
    int fg = 7;
    int bg = 16;
    char startcolor[10] = "";

    // find the last colors used before this point in the buffer
    for (int i = start; i >= 0; i--) {        
        for (int ii = (int)strlen(scrollLines[i]) - 2; ii >= 5; ii--) {
            if (scrollLines[i][ii] == '|' && ii < ((int)strlen(scrollLines[i]) - 2)) { // check the next 2 characters for digits
                if (isdigit(scrollLines[i][ii + 1]) && isdigit(scrollLines[i][ii + 2])) {
                    int pcci = 0;
                    char pcc[3] = "";
                    strncpy_s(pcc, sizeof(pcc), scrollLines[i] + ii + 1, 2);
                    pcci = atoi(pcc);
                    if (pcci > 0 && pcci <= 15 && fg == 7) {
                        fg = pcci;
                    }
                    else if (pcci > 16 && pcci < 24 && bg == 16) {
                        bg = pcci;
                    }
                }
            }
            if (fg != 7 || bg != 16) {
                break;
            }
        }
        if (fg != 7 || bg != 16) {
            break;
        }
    }
    _snprintf_s(startcolor, sizeof(startcolor), -1, "|%02d|%02d", fg, bg);
    for (int i = start; i < end && row < height; i++) {
        clearChatRow(row);
        if (i == start) {
            dispEmuPipe(startcolor, TRUE);
        }
        if (gNickListVisible) {
            // Lines wrapped before the sidebar was shown can be wider than the
            // chat area now is; clip them so they never draw over the sidebar.
            dispEmuPipeLimited(scrollLines[i], TRUE, chatWidth() - 1);
        }
        else {
            dispEmuPipe(scrollLines[i], TRUE);
        }
        row = row + 1;
    }
}

// Refresh the scrollLines and re-display the latest lines when 
// exiting scrollback, in case any were received while editing.
/**
 * Redraws the chat area from the end of the scrollback.
 *
 * With resume set, chat is also un-paused, in the same step as the snapshot of the
 * scrollback that gets drawn. That matters: while the chat is paused, incoming
 * messages are only appended to the scrollback. If the snapshot and the un-pausing
 * are separate steps, a message that arrives in between is in the scrollback but
 * was never drawn. Done together (and with queueIncomingMessage() holding the same
 * lock when it files a message), every message is either in the snapshot or goes
 * through the normal queue and is drawn by the main loop.
 */
static void repaintChat(bool resume) {
    int height = od_control.user_screen_length - 2;
    char** scrollLines;
    EnterCriticalSection(&gScrollLock);
    char* tail = lastNLines(gScrollBack, height + 1); // small margin for the scroll math
    int scrollLineCount = split(tail, '\n', &scrollLines); // a private copy, safe to use after unlocking
    if (resume) {
        gIsChatPaused = false;
    }
    LeaveCriticalSection(&gScrollLock);
    int scrollPos = scrollLineCount - height;
    if (scrollPos < 0) {
        scrollPos = 0;
    }
    scrollToScrollbackSection(scrollLines, scrollPos, scrollLineCount, height);
    freeSplitResult(scrollLines, scrollLineCount);
    drawNickList(); // no-op unless the sidebar is showing
}

void scrollToLatest() {
    repaintChat(false);
}

/**
 * Repaints the chat area and resumes live display of incoming messages.
 */
void resumeChat() {
    repaintChat(true);
}

void print_centered(const char* str, int total_width) {
    int len = (int)strlen(str);
    if (len >= total_width) {
        printf("%s\n", str);
        return;
    }
    int padding = (total_width - len) / 2;
    od_printf("%*s%s%*s``", padding, "", str, padding, "");
}

/**
 *
 * initialScroll:
 *  - how far up to scroll when entering scrollback mode
 * 
 * mode: 
 *  - 0 = Standard scrollback
 *  - 1 = Mention scrollback
 * 
 */
void enterScrollBack(int initialScroll, int mode) {
    bool exitScrollback = false;
    int height = od_control.user_screen_length - 2;
    char** scrollLines;
    EnterCriticalSection(&gScrollLock);
    gIsChatPaused = true; // pause the chat before doing anything else, and copy the buffer in the same step
    int scrollLineCount = split(mode==0?gScrollBack:gMentions, '\n', &scrollLines);
    LeaveCriticalSection(&gScrollLock);
    int scrollMax = scrollLineCount - height;
    if (scrollMax < 0) {
        scrollMax = 0;
    }
    int scrollPos = scrollMax - initialScroll;
    if (scrollPos < 0) {
        scrollPos = 0;
    }

    // Clear the visible chat window before displaying the scrollback
    for (int i = 1; i < height; i++) {
        clearChatRow(i);
    }
    
    od_set_cursor(od_control.user_screen_length, 1); // input line
    od_printf("``");
    od_clr_line();
    scrollToScrollbackSection(scrollLines, scrollPos, scrollLineCount, height);
    od_set_cursor(od_control.user_screen_length - 2, 1); // status line #1
    od_printf("`%s %s`", gTopicFg1, gTopicBg1);
    od_clr_line();
    od_printf("` %s %s`%12.12s`%s %s`:          `%s %s`%s`%s %s`/`%s %s`%s`%s %s`/`%s %s`PGUP`%s %s`/`%s %s`PGDN`%s %s`/`%s %s`HOME`%s %s`/`%s %s`END`%s %s`   `%s %s`ENTER`%s %s` to return to chat  ",
        gTopicFg1, gTopicBg1,
        mode == 0 ? "Scrollback" : "Mentions",
        gTopicFg2, gTopicBg2,
        gTopicFg1, gTopicBg1, (_stricmp(PLATFORM, "Windows") != 0 && od_control.od_force_local) ? "UP" : "\030", gTopicFg2, gTopicBg2,
        gTopicFg1, gTopicBg1, (_stricmp(PLATFORM, "Windows") != 0 && od_control.od_force_local) ? "DOWN" : "\031", gTopicFg2, gTopicBg2,
        gTopicFg1, gTopicBg1, gTopicFg2, gTopicBg2,
        gTopicFg1, gTopicBg1, gTopicFg2, gTopicBg2,
        gTopicFg1, gTopicBg1, gTopicFg2, gTopicBg2,
        gTopicFg1, gTopicBg1, gTopicFg2, gTopicBg2,
        gTopicFg1, gTopicBg1, gTopicFg2, gTopicBg2
    );

    od_set_cursor(od_control.user_screen_length - 1, 1); // status line #2
    od_clr_line();
    od_printf("`flashing %s %s`", gTopicFg1, gTopicBg1);
    print_centered("* * * CHAT PAUSED * * *", ((int)od_control.user_screenwidth-1));
    od_printf("``");

    tODInputEvent InputEvent;

    while (!exitScrollback) {

        od_set_cursor(od_control.user_screen_length - 2, 18);
        od_printf("`%s %s`%3.0f`%s %s`%c`%s %s` ``",
            gTopicFg1, gTopicBg1,
            (scrollPos / (scrollMax + 0.1)) * 100,
            gTopicFg2, gTopicBg2, 
            '%',
            gTopicFg2, gTopicBg2);            

        od_get_input(&InputEvent, OD_NO_TIMEOUT, GETIN_NORMAL);

        if (InputEvent.EventType == EVENT_EXTENDED_KEY)
        {
            switch (InputEvent.chKeyPress)
            {
            case OD_KEY_UP:
                scrollPos = scrollPos - 1;
                if (scrollPos < 0) {
                    scrollPos = 0;
                }
                scrollToScrollbackSection(scrollLines, scrollPos, scrollLineCount, height);
                break;

            case OD_KEY_DOWN:
                scrollPos = scrollPos + 1;
                if (scrollPos > scrollMax) {
                    scrollPos = scrollMax;
                }
                scrollToScrollbackSection(scrollLines, scrollPos, scrollLineCount, height);
                break;

            case '\x10':
            case OD_KEY_PGUP:
                scrollPos = scrollPos - (height-1);
                if (scrollPos < 0) {
                    scrollPos = 0;
                }
                scrollToScrollbackSection(scrollLines, scrollPos, scrollLineCount, height);
                break;

            case '\x0e':
            case OD_KEY_PGDN:
                scrollPos = scrollPos + (height-1);
                if (scrollPos > scrollMax) {
                    scrollPos = scrollMax;
                }
                scrollToScrollbackSection(scrollLines, scrollPos, scrollLineCount, height);
                break;

            case OD_KEY_HOME:
                scrollPos = 0;
                scrollToScrollbackSection(scrollLines, scrollPos, scrollLineCount, height);
                break;

            case OD_KEY_END:
                scrollPos = scrollMax;
                scrollToScrollbackSection(scrollLines, scrollPos, scrollLineCount, height);
                break;
            }
        }
        else if (InputEvent.EventType == EVENT_CHARACTER) {
            if (InputEvent.chKeyPress == 13 || InputEvent.chKeyPress == 10 || InputEvent.chKeyPress == 27) {
                exitScrollback = true;
                break;
            }
        }
    }
    freeSplitResult(scrollLines, scrollLineCount);

    // refresh the scrollLines and re-display the latest lines when exiting scrollback, in 
    // case any were received while scrolling.
    resumeChat();
    drawStatusBar();
    resetInputLine();
    od_printf(CHAT_CURSOR, CURSOR_COLORS[user.textColor]);
}

/**
 *  Adds a string to the Scrollback OR to the Mentions
 *   mode=0: regular chat history scrollback
 *   mode=1: mention history
 */
void addToScrollBack(char* msg, int mode) {
    EnterCriticalSection(&gScrollLock); // the incoming thread appends while the main thread may be reading
    const size_t a = strlen(mode == 0 ? gScrollBack : gMentions);
    const size_t b = strlen(msg);
    const size_t size_ab = a + b + 2;
    char* tmp = realloc(mode == 0 ? gScrollBack : gMentions, size_ab);
    if (tmp != NULL) {
        memcpy(tmp + a, msg, b + 1);
        if (mode == 0) {
            gScrollBack = tmp;
        }
        else if (mode==1) {
            gMentions = tmp;
        }
        strcat_s(mode == 0 ? gScrollBack : gMentions, size_ab, "\n");
    }
    LeaveCriticalSection(&gScrollLock);
}

/**
 * Appends src to dest, tracking a running write offset (*destlen) so a
 * sequence of appends is O(n) in total instead of the O(n^2) that repeated
 * strcat_s() calls would produce -- each strcat_s() call re-scans dest from
 * the start to find where to write, which adds up over the many small
 * appends a word-wrap pass makes. Always leaves dest NUL-terminated and
 * never writes past destsize, silently truncating if src doesn't fit.
 */
static void wrapAppend(char* dest, size_t destsize, size_t* destlen, const char* src) {
    if (*destlen >= destsize - 1) {
        return; // no room left at all
    }
    size_t srclen = strlen(src);
    size_t remaining = destsize - *destlen - 1;
    size_t copylen = (srclen < remaining) ? srclen : remaining;
    memcpy(dest + *destlen, src, copylen);
    *destlen += copylen;
    dest[*destlen] = '\0';
}

void displayMessage(char* msg, bool mention) {
    // A size of 512 allows for the standard 140 char message, plus line wraps, pipe codes, and the timestamp.
    char copyMsg[512] = ""; // This holds a copy of the source message while we're processing it.
    char dispMsg[512] = ""; // This will be the final message after adding line wraps.
    char timeStamp[30] = ""; // This holds the message timestamp.
    char* tmpstmp = getTimestamp();
    _snprintf_s(timeStamp, sizeof(timeStamp), -1, (mention ? "|00|23%s|26\x1b[5m\376\x1b[0m|07" : "|08|16%s|07 "), tmpstmp);
    free(tmpstmp);
    // Truncate rather than fail: a server line can now be far longer than this buffer
    // (packets are no longer capped in transit), and strcpy_s() aborts the whole
    // program on Windows when the source doesn't fit.
    strncpy_s(copyMsg, sizeof(copyMsg), msg, -1);
    const int cw = chatWidth(); // usable chat width (narrower while the nick list is showing)

    if (strLenWithoutPipecodes(copyMsg) >= (cw - 7)) {

        // This code wraps the text neatly if it's too long for the terminal width,
        // by breaking it apart word by word and building a new string, calculating 
        // the line length as each one gets re-appended, and inserting an indented
        // CR-LF when a new line is needed.
        //
        // Since we're using strtok_s to tokenize the message string, this does have
        // the side effect of eliminating consecutive spaces if the message string is
        // long enough to require wrapping.
        //
        int linelen = 0;
        int tokencnt = 0;
        int tokenLen = 0;
        char wrappedMsg[512] = "";
        size_t wrappedLen = 0; // running write offset into wrappedMsg, for wrapAppend()
        char* token;
        char* context = NULL;
        token = strtok_s(copyMsg, " ", &context);
        while (token != NULL) {
            bool breakUpLongToken = false;
            tokenLen = strLenWithoutPipecodes(token);
            if (tokenLen > cw - 8) { // single word is longer than the terminal width
                breakUpLongToken = true; // so it needs broken up down below.
            }
            else {
                linelen = linelen + tokenLen + 1;
            }
            if (!breakUpLongToken && (linelen > (cw - 8))) {
                wrapAppend(wrappedMsg, sizeof(wrappedMsg), &wrappedLen, "\r\n      \300");
                linelen = 3 + (tokenLen + 1);
            }
            if (breakUpLongToken) {
                // A single token wider than a full line needs breaking into
                // as many chunks as it takes to fit, not just the one or two
                // the old code assumed -- a long enough token (or a narrow
                // enough terminal) could need more than that. Each chunk
                // always starts on its own fresh line rather than using
                // whatever's left over from the current line: besides being
                // simpler, that avoids the old breakPoint = width - linelen - 7
                // arithmetic, which depended on an undocumented, easy-to-break
                // exact relationship between this function's -7 and -8
                // margins to avoid ever going non-positive.
                //
                // MSG_LEN comfortably covers the longest a single token can
                // ever be (the whole message, if it contains no spaces at
                // all), so no chunk buffer here can be under-sized the way
                // the old 100-byte tkn1/tkn2/tkn3 buffers could be.
                wrapAppend(wrappedMsg, sizeof(wrappedMsg), &wrappedLen, "\r\n      \300 ");
                char* remainder = token;
                int chunkWidth = cw - 9;
                if (chunkWidth < 1) { chunkWidth = 1; } // pathologically narrow terminal -- always make progress
                while (strLenWithoutPipecodes(remainder) > chunkWidth) {
                    char chunk[MSG_LEN] = "";
                    strncpy_s(chunk, sizeof(chunk), remainder, chunkWidth);
                    wrapAppend(wrappedMsg, sizeof(wrappedMsg), &wrappedLen, chunk);
                    wrapAppend(wrappedMsg, sizeof(wrappedMsg), &wrappedLen, "\r\n      \300 ");
                    remainder += chunkWidth;
                }
                wrapAppend(wrappedMsg, sizeof(wrappedMsg), &wrappedLen, remainder);
                linelen = 3 + (int)strlen(remainder) + 1;
            }
            else {
                if (tokencnt > 0) {
                    wrapAppend(wrappedMsg, sizeof(wrappedMsg), &wrappedLen, " ");
                }
                wrapAppend(wrappedMsg, sizeof(wrappedMsg), &wrappedLen, token);
            }
            tokencnt = tokencnt + 1;
            token = strtok_s(NULL, " ", &context);
        }
        strncpy_s(copyMsg, sizeof(copyMsg), wrappedMsg, -1); // wrapping adds indent/line-break characters, so this can outgrow copyMsg
    }

    _snprintf_s(dispMsg, sizeof(dispMsg), -1, "%s%s\x1b[0m", timeStamp, copyMsg);

    // Save this message to the chat scrollback buffer
    addToScrollBack(dispMsg, 0);
    if (mention) {
        addToScrollBack(dispMsg, 1);
    }
    if (!gIsChatPaused) {
		od_scroll(1, 1, cw, od_control.user_screen_length - 3, countOfChars(dispMsg, '\n') + 1, 0);
		od_set_cursor(od_control.user_screen_length - (2 + countOfChars(dispMsg, '\n') + 1), 1);
		dispEmuPipe(dispMsg, TRUE);
    }
}

/**
 * Reads the twits into the gTwits array.
 */
void loadTwits() {
    FILE* tfile;
#if defined(WIN32) || defined(_MSC_VER)  
    fopen_s(&tfile, gTwitFile, "r");
#else
    tfile = fopen(gTwitFile, "r");
#endif
    char* tbuf = malloc(40);
    strcpy_s(tbuf, 40, "");
    if (tfile != NULL) {
        char tline[40] = "";
        while (fgets(tline, sizeof(tline), tfile)) {
            const size_t a = strlen(tbuf);
            const size_t b = strlen(tline);
            const size_t size_ab = a + b + 1;
            char* tmp = realloc(tbuf, size_ab);
            if (tmp != NULL) {
                memcpy(tmp + a, tline, b + 1);
                tbuf = tmp;
            }
        }
        fclose(tfile);
        char** oldTwits = gTwits;
        int oldTwitCount = gTwitCount;
        EnterCriticalSection(&gChattersLock);
        gTwitCount = split(tbuf, '\n', &gTwits);
        LeaveCriticalSection(&gChattersLock);
        freeSplitResult(oldTwits, oldTwitCount);
    }
    free(tbuf);
}

bool checkTwit(char* twit) {
    bool isTwit = false;
    EnterCriticalSection(&gChattersLock);
    for (int i = 0; i < gTwitCount; i++) {
        if (_stricmp(gTwits[i], twit) == 0) {
            isTwit = true;
            break;
        }
    }
    LeaveCriticalSection(&gChattersLock);
    return isTwit;
}

/**
 * Add the new twit to the file, and then read the file into the gTwits array...
 *
 */
void addTwit(char* twit) {
    char result[140] = "";
    if (checkTwit(twit)) {
        _snprintf_s(result, sizeof(result), -1, "|15* |14%s |07already in twit list.", twit);
        displayMessage(result, false);
        return;
    }
    FILE* tfile;
#if defined(WIN32) || defined(_MSC_VER)  
    fopen_s(&tfile, gTwitFile, "a");
#else
    tfile = fopen(gTwitFile, "a");
#endif
    if (tfile != NULL) {
        fprintf(tfile, "%s\n", twit);
        fclose(tfile);
        loadTwits();
        if (checkTwit(twit)) {
            _snprintf_s(result, sizeof(result), -1, "|15* |14%s |07added to twit list.", twit);
            displayMessage(result, false);
        }
    }
}

/**
 * Rewrites the twit list, ommitting the one to be deleted.
 */
void removeTwit(char* twit) {
    bool wasInList = false;
    remove(gTwitFile);
    od_sleep(100);
    FILE* tfile;
#if defined(WIN32) || defined(_MSC_VER)  
    fopen_s(&tfile, gTwitFile, "w");
#else
    tfile = fopen(gTwitFile, "w");
#endif
    if (tfile != NULL) {
        for (int i = 0; i < gTwitCount; i++) {
            if (_stricmp(gTwits[i], twit) != 0 && strlen(gTwits[i]) > 0) {
                fprintf(tfile, "%s\n", gTwits[i]);
            }
            else if (_stricmp(gTwits[i], twit) == 0) {
                wasInList = true;
            }
        }
        fclose(tfile);
    }
    loadTwits();
    if (!checkTwit(twit) && wasInList) {
        char result[140] = "";
        _snprintf_s(result, sizeof(result), -1, "|15* |14%s |07removed from twit list.", twit);
        displayMessage(result, false);
    }
}

/**
 *  This function takes an incoming message string,
 *  and temporarily stores it to the "messageQueue"
 *  struct. If it's already holding a message, it waits
 *  until it's NULL.
 *
 *  If chat is currently paused (because the user is
 *  viewing scrollback or mentions), the incoming message
 *  gets stored directly to the scrollback.
 */
void queueIncomingMessage(char* msg, bool mention) {
    // Deciding "is chat paused?" and, if it is, filing the message in the scrollback
    // must be one step: resumeChat() takes the same lock to snapshot the scrollback
    // and un-pause, so a message is either in that snapshot or takes the normal
    // route below. Otherwise one arriving in between is never drawn.
    EnterCriticalSection(&gScrollLock);
    if (gIsChatPaused) {
        // displayMessage() has built-in handling for adding wrapped messages to the
        // scrollback, and doesn't draw anything while chat is paused.
        displayMessage(msg, mention);
        LeaveCriticalSection(&gScrollLock);
        return;
    }
    LeaveCriticalSection(&gScrollLock);

    while (strlen(mq.message) > 0) {
        od_sleep(1);
    }
    strncpy_s(mq.message, sizeof(mq.message), msg, -1); // truncate, never abort, on an over-long line
    mq.isMention = mention;
}

void listThemesInChat() {
    char** themeList;
    int count = getThemes(&themeList);
    qsort(themeList, count, sizeof(char*), compareStringsIgnoreCase);
    displayMessage("|15* Pick a theme with |09/theme |10name", false);
    char line[100] = "";
    for (int i = 0; i < count; i++) {
        if (i + 2 < count) {
            _snprintf_s(line, sizeof(line), -1, "|08* - |07%-20s - |07%-20s - |07%-20s", themeList[i], themeList[i + 1], themeList[i + 2]);
            i = i + 2;
        } else if (i + 1 < count) {
            _snprintf_s(line, sizeof(line), -1, "|08* - |07%-20s - |07%-20s", themeList[i], themeList[i + 1]);
            i = i + 1;
        }
        else {
            _snprintf_s(line, sizeof(line), -1, "|08* - |07%s", themeList[i]);
        }
        lstr(line);
        removeSubstr(line, ".ans");
        displayMessage(line, false);
    }
    displayMessage("|15* Pick a DYNAMIC theme with |09/theme |10*color", false);
    displayMessage("|08* - |08*black |01*blue |02*green |03*cyan |04*red |05*magenta |06*brown |07*grey ", false);
    freeSplitResult(themeList, count);
    displayMessage("|08__", false);
}

void displayFileInChat(char* filename) {
    FILE* extFile;
#if defined(WIN32) || defined(_MSC_VER)  
    fopen_s(&extFile, filename, "rb");
#else
    extFile = fopen(filename, "rb");
#endif
    if (extFile != NULL) {
        char line[200] = "";
        while (fgets(line, sizeof(line), extFile)) {  
            removeChar(line, '\n');
            displayMessage(line, false);
        }
        displayMessage("|08__", false);
        fclose(extFile);
    }
    else {
        displayMessage("|15* |14Help topic not found", false);
        displayMessage("|08__", false);
    }
}

void displayFile(char* filename, bool autopause) {
    FILE* extFile;
#if defined(WIN32) || defined(_MSC_VER)  
    fopen_s(&extFile, filename, "rb");
#else
    extFile=fopen(filename, "rb");
#endif            
    int lineCounter = 0;
    if (extFile != NULL) {
        char line[250] = "";
        while (fgets(line, sizeof(line), extFile)) {
            od_printf("\r"); // why???
            dispEmuPipe(line, TRUE);
            if (autopause && (lineCounter >= ((int)od_control.user_screen_length) - 2)) {
                doPause();
                lineCounter = 0;
            }
            lineCounter = lineCounter + 1;
        }
        fclose(extFile);
        od_printf("\r\n");
    }
}

/**
 * Shows or hides the nick list sidebar and repaints the chat area at its new width.
 */
void toggleNickList() {
    if (!gNickListVisible && ((int)od_control.user_screenwidth) < NICKLIST_MIN_SCREEN_WIDTH) {
        char msg[100] = "";
        _snprintf_s(msg, sizeof(msg), -1, "|15* |14The nick list needs a terminal at least %d columns wide", NICKLIST_MIN_SCREEN_WIDTH);
        displayMessage(msg, false);
        return;
    }
    gIsChatPaused = true; // hold incoming messages (they go straight to the scrollback) while we repaint
    if (gNickListVisible) {
        gNickListVisible = false;
        blankNickListArea();
    }
    else {
        gNickListVisible = true;
        gNickListScroll = 0;
    }
    user.showNicks = gNickListVisible; // remember the choice for next time
    saveUser(&user, gUserDataFile);
    resumeChat(); // repaints the chat area at its new width, and the sidebar if it's showing
    drawStatusBar();
    resetInputLine();
    od_printf(CHAT_CURSOR, CURSOR_COLORS[user.textColor]);
}

void processUserCommand(char* cmd, char* params) {
    char prefix[80] = "";
    if (_stricmp(cmd, "quit") == 0 || _stricmp(cmd, "q") == 0) {
        sendMsgPacket(&mrcSock, "NOTME", "", "", user.exitMessage);
        sendMsgPacket(&mrcSock, "SERVER", "", "", "LOGOFF");
        gIsInChat = false;
    }
    else if (_stricmp(cmd, "join") == 0 || _stricmp(cmd, "j") == 0) {
        char newRoom[31] = "";
        strncpy_s(newRoom, sizeof(newRoom), params, -1); 
        removeChar(newRoom, '#');       // no #
        replaceChar(newRoom, ' ', '_'); // Single word
        stripPipeCodes(newRoom);        // No pipe codes
        if (strlen(newRoom) == 0) {
            displayMessage("|15* |14No room specified|07.", false);
            return;
        }
        char newRoomCmd[80] = ""; // Needs to be long enough to hold the old room, new room, and NEWROOM command.
        _snprintf_s(newRoomCmd, sizeof(newRoomCmd), -1, "NEWROOM:%s:", gRoom); // include the OLD room as the first parameter...
        sendCmdPacket(&mrcSock, newRoomCmd, newRoom); // the NEW room will be included as the second parameter...
        strncpy_s(gRoom, sizeof(gRoom), newRoom, -1); 
        sendCmdPacket(&mrcSock, "USERLIST", ""); // Need a new user list after joining a different room
    }
    else if (_stricmp(cmd, "topic") == 0) {              
        stripPipeCodes(params);  // No pipe codes
        char newTopicCmd[30] = "";
        _snprintf_s(newTopicCmd, sizeof(newTopicCmd), -1, "NEWTOPIC:%s:", gRoom);
        sendCmdPacket(&mrcSock, newTopicCmd, params);
    }
    else if (strcmp(cmd, "?") == 0) {
        sendCmdPacket(&mrcSock, "help", "");
    }
    else if (_stricmp(cmd, "rooms") == 0) {
        sendCmdPacket(&mrcSock, "list", "");
    }
    else if (_stricmp(cmd, "me") == 0) {
        _snprintf_s(prefix, sizeof(prefix), -1, "|15* |13%s ", user.chatterName);
        sendChatMessage("", "", gRoom, prefix, params);
    }
    else if (_stricmp(cmd, "t") == 0 || _stricmp(cmd, "msg") == 0) {
        char to[36] = "";
        char msg[PACKET_LEN] = "";
        int nextspcidx = indexOfChar(params, ' ') + 1;
        if (nextspcidx > 0) {
            strncpy_s(to, sizeof(to), params, nextspcidx - 1);
            _snprintf_s(prefix, sizeof(prefix), -1, "|15* |08(|15%s|08/|14DirectMsg|08) |07", user.chatterName);
            sendChatMessage(to, "", "", prefix, params + nextspcidx);
            _snprintf_s(msg, PACKET_LEN, -1, "|15* |08(|14DirectMsg|08->|15%s|08) |07%s", to, params + nextspcidx);
            displayMessage(msg, false);
        }
    }
    else if (_stricmp(cmd, "r") == 0) {
        char rep[PACKET_LEN] = "";
        _snprintf_s(prefix, sizeof(prefix), -1, "|15* |08(|15%s|08/|14DirectMsg|08) |07", user.chatterName);
        sendChatMessage(gLastDirectMsgFrom, "", "", prefix, params);
        _snprintf_s(rep, PACKET_LEN, -1, "|15* |08(|14DirectMsg|08->|15%s|08) |07%s", gLastDirectMsgFrom, params);
        displayMessage(rep, false);
    }
    else if (_stricmp(cmd, "b") == 0) {
        _snprintf_s(prefix, sizeof(prefix), -1, "|15* |08(|15%s|08/|14Broadcast|08) |07", user.chatterName);
        sendChatMessage("", "", "", prefix, params);
    }
    else if (_stricmp(cmd, "sound") == 0) {
        user.chatSounds = !user.chatSounds;
        char sndstat[50] = "";
        _snprintf_s(sndstat, sizeof(sndstat), -1, "|15* |14Chat sounds |15%s|14.", (user.chatSounds ? "ON" : "OFF"));
        displayMessage(sndstat, false);
    }
    else if (_stricmp(cmd, "ctcp") == 0) {
        char target[36] = "";
        char ctcp_data[50] = "";
        int nextspcidx = indexOfChar(params, ' ');
        if (nextspcidx > 0) {
            strncpy_s(target, sizeof(target), params, nextspcidx);
            _snprintf_s(ctcp_data, sizeof(ctcp_data), -1, "%s %s", target, params + nextspcidx + 1);
            sendCtcpPacket(&mrcSock, (strcmp(target, "*") == 0 || target[0] == '#') ? "" : target, "[CTCP]", ctcp_data);
        }
    }
    else if (_stricmp(cmd, "nick") == 0) {
        gIsChatPaused = true;
        od_disp_emu("\x1b[?25h", TRUE); // re-enable the blinking cursor..
        editDisplayName("chat");
        od_disp_emu("\x1b[?25l", TRUE); // disable the blinking cursor
        resumeChat();
        drawStatusBar();
        resetInputLine();
        od_printf(CHAT_CURSOR, CURSOR_COLORS[user.textColor]);
    }
    else if (_stricmp(cmd, "set") == 0) {
        gIsChatPaused = true;
        od_disp_emu("\x1b[?25h", TRUE); // re-enable the blinking cursor..
        enterChatterSettings("chat");
        od_disp_emu("\x1b[?25l", TRUE); // disable the blinking cursor
        resumeChat();
        drawStatusBar();
        resetInputLine();
        od_printf(CHAT_CURSOR, CURSOR_COLORS[user.textColor]);
    }
    else if (_stricmp(cmd, "twit") == 0) {
        char action[10] = "";
        int nextspcidx = indexOfChar(params, ' ') + 1;
        if (nextspcidx > 0) {
            strncpy_s(action, sizeof(action), params, nextspcidx - 1);
            if (_stricmp(action, "add") == 0 && _stricmp(params + 4, user.chatterName) != 0) {
                addTwit(params + 4);                
            } else if (_stricmp(action, "del") == 0) {
                removeTwit(params + 4);
            }
        }
        else if (_stricmp(params, "clear") == 0) {
            gTwitCount = split("", '\n', &gTwits);
            remove(gTwitFile);
            displayMessage("|15* |07Twit list cleared|08.", false);
        }
        else if (_stricmp(params, "list") == 0) {
            displayMessage("|09___ |15Twit List|09___", false);
            displayFileInChat(gTwitFile);
        }
    }
    else if (_stricmp(cmd, "help") == 0) {
        cleanUpFilename(params);
        char helpfile[30] = "";
        _snprintf_s(helpfile, sizeof(helpfile), -1, "screens%chelp%s.txt", PATH_SEP, strlen(params) > 0 ? params : "");
        displayFileInChat(helpfile);
    }
    else if (_stricmp(cmd, "quote") == 0) {
        sendCmdPacket(&mrcSock, params, "");
    }
    else if (_stricmp(cmd, "redraw") == 0) {
        drawStatusBar();
        drawNickList();
        displayMessage("|15* |14Status bar redrawn", false);
    }
    else if (_stricmp(cmd, "scroll") == 0) {
        enterScrollBack(0, 0);
    }
    else if (_stricmp(cmd, "mentions") == 0) {
        gMentionCount = 0;
        enterScrollBack(0, 1);
        updateMentions();
    }
    else if (_stricmp(cmd, "theme") == 0) {
        if (strlen(params) == 0) {
            listThemesInChat();
        }
        else {
            if (params[0] == '*') { // dynamic theme indicator
                strncpy_s(user.theme, sizeof(user.theme), params, -1);
            }
            else {
                char safeThemeName[130] = "";
                strcpy_s(safeThemeName, sizeof(safeThemeName), params);
                cleanUpFilename(safeThemeName);   // strips /, \, and other path-unsafe characters
                _snprintf_s(user.theme, sizeof(user.theme), -1, "%s.ans", safeThemeName);
            }
            loadTheme();
            drawStatusBar();
        }
    }
    else if (_stricmp(cmd, "toggle_nicks") == 0) {
        toggleNickList();
    }
    else if (_stricmp(cmd, "cls") == 0) {
        gIsChatPaused = true;
        // Insert a screen's worth of blank lines to the chat history, and then
        // scroll to the first blank line.
        // We'll add a line indicating that the screen was cleared, and when.
        displayMessage("|15 * * * CHAT AREA CLEARED * * * |07", false);
        for (int i = 0; i < od_control.user_screen_length - 3; i++) {
            addToScrollBack(" ", 0);
        }
        resumeChat();
        drawStatusBar();
        resetInputLine();
        od_printf(CHAT_CURSOR, CURSOR_COLORS[user.textColor]);
    }
    else if (_stricmp(cmd, "client_version") == 0) {        
        char verStr[80] = "";
        _snprintf_s(verStr, sizeof(verStr), -1, "|14* |15%s v%s.%s (%s %s) %s [%s]", TITLE, PROTOCOL_VERSION, UMRC_VERSION, PLATFORM, ARC, LAST_CODE_CHANGE, AUTHOR_INITIALS);
        if (_stricmp(params, "$") == 0) {
            _snprintf_s(prefix, sizeof(prefix), -1, "%s ", gDisplayChatterName);
            sendChatMessage("", "", gRoom, prefix, verStr);
        }
        else {
            displayMessage(verStr, false);
        }
    }
    else if (_stricmp(cmd, "client_version") == 0) {
        char verStr[80] = "";
        _snprintf_s(verStr, sizeof(verStr), -1, "|14* |15%s v%s.%s (%s %s) %s [%s]", TITLE, PROTOCOL_VERSION, UMRC_VERSION, PLATFORM, ARC, LAST_CODE_CHANGE, AUTHOR_INITIALS);
        displayMessage(verStr, false);
        ustr(cmd);
        sendCmdPacket(&mrcSock, cmd, params);
    }

    // Any other server command goes straight to the server and processed there.
    // If the server received an invalid command, it will let the user know.
    else {
        ustr(cmd);
        sendCmdPacket(&mrcSock, cmd, params);        
        // request a new USERLIST when checking the current users
        if (_stricmp(cmd, "users") == 0 ||
            _stricmp(cmd, "whoon") == 0 ||
            _stricmp(cmd, "chatters") == 0) {
            sendCmdPacket(&mrcSock, "USERLIST", "");
        }
    }
}

void processServerMessage(char* svrmsg, char* toUser) {
    if (svrmsg == NULL) { // don't process if there's nothing to process..
        return;
    }
    if (strlen(svrmsg) == 0) {
        return;
    }
    // SERVER commands have a colon after them, so we'll use
    // that to determine the start of the parameter list.
    int cmdsep = indexOfChar(svrmsg, ':');
    int argpos = cmdsep + 1;
    // Implemented SERVER commands - notes provided from the MRC developer wiki on how each is handled:
    //
    if (strncmp(svrmsg, "BANNER", cmdsep) == 0 || strncmp(svrmsg, "NOTIFY", cmdsep) == 0) {
        // This client doesn't currently make special use of banners.
        // If a banner is ever sent, we simply display it in chat.
        //
        // Notification messages have the same structure as a 
        // BANNER packet, so we handle it the same way.
        char banner[512] = "";
        _snprintf_s(banner, sizeof(banner), -1, (strncmp(svrmsg, "BANNER", cmdsep) == 0 ? "|14* |13<|15#|13> |15%s" : "|14* |14<|15!|14> |15%s"), (svrmsg + argpos));
        queueIncomingMessage(banner, false);
    }
    else if (strncmp(svrmsg, "ROOMTOPIC", cmdsep) == 0) {
        // ROOMTOPIC : Server will send new topic when changed
        // - No pipe codes
        // - Room name cannot contain spaces
        // - Topic can contain spaces
        char* topicStart = strchr(svrmsg + argpos, ':');
        if (topicStart != NULL && *(topicStart + 1) != '\0') {
            strncpy_s(gTopic, sizeof(gTopic), topicStart + 1, -1);
            gRoomTopicChanged = true;
        }
    }
    else if (strncmp(svrmsg, "USERROOM", cmdsep) == 0) {
        // USERROOM: Server confirm the room user is in, usually sent after NEWROOM but may be the result of other reasons.[NEW in 1.3]
        // Client must enforce or routing will break
        strncpy_s(gRoom, sizeof(gRoom), (svrmsg + argpos), -1);
        gRoomTopicChanged = true;
    }
    else if (strncmp(svrmsg, "USERNICK", cmdsep) == 0) {
        // USERNICK : Server confirm the nick user can use, usually sent after IAMHERE but may be the result of other reasons. [NEW in 1.3]
        // Client must enforce or routing will break.
        // This will be used to avoid delivery conflict in case 2 users with the same nick on 2 different BBSes are connected.
        // The server will append a number to the original nick to resolve the conflict.
        strncpy_s(user.chatterName, sizeof(user.chatterName), (svrmsg + argpos), -1);
        _snprintf_s(gDisplayChatterName, sizeof(gDisplayChatterName), -1, "|%02d|%02d%c|%02d|%02d%s%s|16", user.chatterNamePrefixFgColor, user.chatterNamePrefixBgColor, user.chatterNamePrefix, user.chatterNameFgColor, user.chatterNameBgColor, user.chatterName, user.chatterNameSuffix);
        // inform the user of the change...
        char nicknotice[141] = "";
        _snprintf_s(nicknotice, sizeof(nicknotice), -1, "|15* |08(|14Notice|08) |07The MRC server has updated your name to |15%s|07.", user.chatterName);
        queueIncomingMessage(nicknotice, true);
        stripPipeCodes(nicknotice);
        writeToLog(nicknotice, PROGRAM, od_control.user_handle);
        // Inform the bridge of the username change, so it can continue to route messages
        sendCmdPacket(&mrcSock, "NICKCHANGED:", user.chatterName);
    }
    else if (strncmp(svrmsg, "TERMINATE", cmdsep) == 0) {
        // TERMINATE: Server requests the client interface to terminate.[NEW in 1.3]
        // Client must enforce
        // This is to allow for the chat interface to gracefully terminate the connection.
        queueIncomingMessage((svrmsg + argpos), true);
        writeToLog("User was terminated by the server", PROGRAM, od_control.user_handle);
        writeToLog((svrmsg + cmdsep), PROGRAM, od_control.user_handle);
        gIsInChat = false;
    }
    else if (strncmp(svrmsg, "USERLIST", cmdsep) == 0) {
        char** newChatters;
        int newCount = split((svrmsg + argpos), ',', &newChatters);
        qsort(newChatters, newCount, sizeof(char*), compareStringsIgnoreCase);
        EnterCriticalSection(&gChattersLock);
        char** oldChatters = gChattersInRoom;
        int oldCount = gChatterCount;
        gChattersInRoom = newChatters;
        gChatterCount = newCount;
        LeaveCriticalSection(&gChattersLock);
        freeSplitResult(oldChatters, oldCount);
        gUserCountChanged = true;
        gNickListChanged = true; // the main thread redraws the sidebar (if it's showing)
    }
    else if (strncmp(svrmsg, "LATENCY", cmdsep) == 0) {
        strncpy_s(gLatency, sizeof(gLatency), (svrmsg + argpos), -1);
        gLatencyChanged = true;
    }
    else if (strncmp(svrmsg, "RECONNECT", cmdsep) == 0) {
        queueIncomingMessage("|15* |08(|14Notice|08) |07MRC host connection re-established!", false);
        // Rejoin the room if re-connecting to the host
        sendCmdPacket(&mrcSock, "IAMHERE", "");
        sendCmdPacket(&mrcSock, "NEWROOM::", gRoom);
        writeToLog("MRC host connection re-established", PROGRAM, od_control.user_handle);
    }
    else if (strncmp(svrmsg, "STATS", cmdsep) == 0)
    {
        int act = 0;
        char** stat;
        int statCount = split(svrmsg+6, ' ', &stat);
        if (statCount >= 4) {
            gBBSes = atoi(stat[0]);
            gRooms = atoi(stat[1]);
            gUsers = atoi(stat[2]);
            gActivity = atoi(stat[3]);
            gServerStatsChanged = true;
        }
        freeSplitResult(stat, statCount);
    }    
    // Just display the whole incoming server message if it's not a recognized command string,
    // since it's most likely an informational message from the SERVER.
    else if (strlen(toUser) == 0 || _stricmp(toUser, user.chatterName) == 0) {
        queueIncomingMessage(svrmsg, false);
    }
}

void processCtcpCommand(char* body, char* toUser, char* fromUser) {

    if (strncmp(body, "[CTCP] ", 7) == 0 && (_stricmp(toUser, user.chatterName) == 0 || strlen(toUser) == 0))
    {
        // body is expected to look like:
        //   "[CTCP] <senderName> <target> <cmd> [args...]"
        // (see how "ctcp" the slash-command builds ctcp_data as
        // "target cmd..." and sendCtcpPacket wraps that as
        // "p senderName data" -- so two tokens, sender name and target,
        // are embedded before the actual command).
        //
        // The previous version located <cmd> by adding strlen(fromUser) and
        // strlen(toUser) -- lengths of separate packet fields -- to a fixed
        // offset, assuming they matched the text actually embedded in body.
        // Nothing guarantees that, so a body that doesn't match the packet's
        // fromUser/toUser fields (malformed, or simply a different/older
        // client) could push that offset past the end of body, and
        // strcpy_s() would then start reading from wherever that landed.
        //
        // Instead, find <cmd>'s start by walking body's own content: skip
        // the literal "[CTCP] " prefix, then skip past the next two
        // space-delimited tokens (sender name, then target).
        char* cursor = body + 7;
        for (int i = 0; i < 2; i++) {
            cursor = strchr(cursor, ' ');
            if (cursor == NULL || *(cursor + 1) == '\0') {
                return; // malformed CTCP command -- no command portion present
            }
            cursor += 1;
        }
        char* cmdStart = cursor;
        char cmdStr[80] = "";
        char repStr[80] = "";
        strcpy_s(cmdStr, sizeof(cmdStr), cmdStart);
        if (_strnicmp(cmdStr, "VERSION", 7) == 0) {
            _snprintf_s(repStr, sizeof(repStr), -1, "VERSION %s(%c) v%s.%s %s [%s]", TITLE, tolower(PLATFORM[0]), PROTOCOL_VERSION, UMRC_VERSION, LAST_CODE_CHANGE, AUTHOR_INITIALS);
        }
        else if (_strnicmp(cmdStr, "TIME", 4) == 0) {
            char* ctcptime = getCtcpDatetime();
            _snprintf_s(repStr, sizeof(repStr), -1, "TIME %s ", ctcptime);
            free(ctcptime);
        }
        else if (_strnicmp(cmdStr, "PING", 4) == 0) {
            // "PING" alone (4 chars, no trailing argument) is valid input --
            // cmdStr + 5 would read past the end of the string in that case.
            const char* pingArg = (strlen(cmdStr) > 5) ? cmdStr + 5 : "";
            _snprintf_s(repStr, sizeof(repStr), -1, "PING %s", pingArg);
        }
        else if (_strnicmp(cmdStr, "CLIENTINFO", 10) == 0) {
            _snprintf_s(repStr, sizeof(repStr), -1, "CLIENTINFO VERSION TIME PING CLIENTINFO");
        }
        else {
            _snprintf_s(repStr, sizeof(repStr), -1, "Unsupported CTCP command: '%s'", cmdStr);
        }
        sendCtcpPacket(&mrcSock, fromUser, "[CTCP-REPLY]", repStr);
    }
    else if (strncmp(body, "[CTCP-REPLY] ", 13) == 0 && _stricmp(toUser, user.chatterName) == 0) {
        // Same fix applied here: locate the reply text by finding the space
        // after the embedded sender name in body, rather than computing
        // "14 + strlen(fromUser)" and trusting it lines up.
        char* replyText = strchr(body + 13, ' ');
        char resp[200] = ""; // needs to be long enough in case of lengthy responses
        strcat_s(resp, sizeof(resp), "* |14[CTCP-REPLY] |10");
        strcat_s(resp, sizeof(resp), fromUser);
        strcat_s(resp, sizeof(resp), " |15");
        if (replyText != NULL && *(replyText + 1) != '\0') {
            strcat_s(resp, sizeof(resp), replyText + 1);
        }
        queueIncomingMessage(resp, false);
        od_sleep(20);
    }
}

void processPacket(char* packet) {
    char* fromUser = "", * fromSite = "", * fromRoom = "", * toUser = "", * msgExt = "", * toRoom = "", * body = "";
    char** field;
    int fieldCount = split(packet, '~', &field);
    if (fieldCount >= 7) {
        fromUser = _strdup(field[0]);
        fromSite = _strdup(field[1]);
        fromRoom = _strdup(field[2]);
        toUser   = _strdup(field[3]);
        msgExt   = _strdup(field[4]);
        toRoom   = _strdup(field[5]);
        body     = _strdup(field[6]);
		
        if (strcmp(fromUser, "SERVER") == 0 && (strcmp(toRoom, gRoom) == 0 || strlen(toRoom) == 0)) {
            processServerMessage(body, toUser);
            // refresh the user list when the SERVER announces joins and exits
            if (strstr(body, "Joining") != NULL ||
                strstr(body, "Leaving") != NULL ||
                strstr(body, "Timeout") != NULL ||
                strstr(body, "Rename") != NULL ||
                strstr(body, "Linked") != NULL ||
                strstr(body, "Unlink") != NULL) {
                sendCmdPacket(&mrcSock, "USERLIST", "");
            }

            // should display SERVER messages to NOTME, if they're to or from the same room
            if (strcmp(toUser, "NOTME") == 0) {
                if ((_stricmp(fromRoom, gRoom) == 0 || strlen(fromRoom) == 0) &&
                    (_stricmp(toRoom, gRoom) == 0 || strlen(toRoom) == 0)) {
                    queueIncomingMessage(body, false);
                }
            }
        }
        else if (strcmp(toRoom, CTCP_ROOM) == 0 && strcmp(fromRoom, CTCP_ROOM) == 0) {
            processCtcpCommand(body, toUser, fromUser);
        }
        else if (strcmp(toUser, "NOTME") == 0) {
            if ((_stricmp(fromRoom, gRoom) == 0 || strlen(fromRoom) == 0) &&
                (_stricmp(toRoom, gRoom) == 0 || strlen(toRoom) == 0)) {
                queueIncomingMessage(body, false);
                sendCmdPacket(&mrcSock, "USERLIST", "");
            }
        }
        else if (
            // messages addressed to the room or to the chatter
            ((strcmp(gRoom, toRoom) == 0 || strlen(toRoom) == 0) && (strlen(toUser) == 0 || _stricmp(toUser, user.chatterName) == 0)) ||
            // broadcast: messages addressed to everyone; no room and no user specified
            (strlen(toRoom) == 0 && strlen(toUser) == 0)) {

            if (checkTwit(fromUser)) {
				//   do nothing
            }

            // Direct message (DirectMsg)
            else if (strlen(toUser) != 0 && strlen(fromUser) != 0) {
                gMentionCount = gMentionCount + 1;
                gMentionCountChanged = true;
                if (user.chatSounds) {
                    od_putch(7);
                }
                queueIncomingMessage(body, true);
                strcpy_s(gLastDirectMsgFrom, sizeof(gLastDirectMsgFrom), fromUser);
            }

            // Standard message
            else {
                if (_stricmp(fromUser, user.chatterName) != 0 && stristr(body, user.chatterName) != NULL) {
                    gMentionCount = gMentionCount + 1;
                    gMentionCountChanged = true;
                    if (user.chatSounds) {
                        od_putch(7);
                    }
                }
                queueIncomingMessage(body, gMentionCountChanged);
            }
        }

        // cleanup 
        free(fromUser);
        free(fromSite);
        free(fromRoom);
        free(toUser);
        free(msgExt);
        free(toRoom);
        free(body);
    }
    freeSplitResult(field, fieldCount);
}

#if defined(WIN32) || defined(_MSC_VER)    
DWORD WINAPI handleIncomingMessages(LPVOID lpArg) {
#else
void* handleIncomingMessages(void* lpArg) {
#endif
    int iResult = 0;
    // Packets are newline-terminated lines of any length (a USERLIST for a busy room
    // runs to many kilobytes) that can arrive split across reads. Reassemble them
    // dynamically rather than into fixed-size buffers.
    struct lineBuffer rx;
    lineBufferInit(&rx, MAX_PACKET_BYTES);
    time_t lastIamHere;
    time(&lastIamHere);
    while (gIsInChat) {
        time_t curtime;
        time(&curtime);
        if (curtime - lastIamHere >= 59) {
            sendCmdPacket(&mrcSock, "IAMHERE:", curtime - gLastActTm > 600 ? "AWAY" : "ACTIVE");
            lastIamHere = curtime;
        }
        char inboundData[RECV_LEN]; // one read's worth; assembled into packets by rx

        while ((iResult = recv(mrcSock, inboundData, (int)sizeof(inboundData), 0)) != 0 && gIsInChat) { // continue till disconnected       
            if (iResult == -1) {
                if (WSAGetLastError() == WSAEMSGSIZE) { // server has more data to send than the buffer can get in one call                   
                    continue; // iterate again to get more data
                }
                else {
                    break;
                }
            }
            else {
                break;
            }
        }
        if (iResult > 0 && !lineBufferAppend(&rx, inboundData, (size_t)iResult)) {
            displayMessage("|12* |14Out of memory", true);
            gIsInChat = false;
        }

        if (!gIsInChat) { // user left chat.. none of the below needs to be executed
            break;
        }

        if (iResult > 0) {
            char* packet;
            while ((packet = lineBufferNextLine(&rx, false)) != NULL) {

                // Check whether the incoming server command should
                // terminate the session, breaking the loop.
                if (!gIsInChat) {
                    free(packet);
                    break;
                }

                if (strstr(packet, "~") != NULL) { // Anything that doesn't contain a tilde 
                    processPacket(packet);         // isn't a valid packet, so it gets skipped.
                    od_sleep(0);
                }
                free(packet);
            }
        }
        else if (iResult == 0) {
            displayMessage("|12* |14Connection closed", true);
            writeToLog("Connection closed", PROGRAM, od_control.user_handle);
            gIsInChat = false;
        }
        else {
            char errstr[50] = "";
            _snprintf_s(errstr, sizeof(errstr), -1, "|12* |14recv failed with error: %d", WSAGetLastError());
            displayMessage(errstr, true);
            stripPipeCodes(errstr);
            writeToLog(errstr, PROGRAM, od_control.user_handle);
            gIsInChat = false;
        }
    }
    lineBufferFree(&rx);
    return 0;
}

/**
 *  This function handles all chat I/O: getting input from the user as
 *  well as updating the screen.
 */
void doChatRoutines(char* input, char* previousInput) {
    bool masking = false;
    bool tabActive = false;           // true if the completion currently in `input` came from a TAB and hasn't been touched since
    char tabOriginalSearch[140] = ""; // the prefix as originally typed, e.g. "bo"
    int tabSearchStart = 0;           // column in `input` where that prefix began
    int tabMatchIndex = -1;           // roster index of the currently-shown match, so the next press can continue from there   
    int tabLastResultLen = 0;   // add alongside the other tab state, reset to 0 whenever tabActive becomes false
    unsigned char key = ' ';
    tODInputEvent InputEvent;
    while (true) {

        // Force unlimited minutes if specified
        if (gNoTimeout && od_control.user_timelimit < 60) {
            od_control.user_timelimit = 60;
        }

        // We can only update the screen from this thread, so we're going to 
        // check for any incoming messages and other changes, and display 
        // them as needed. Then we'll handle user input        
        bool shown = false;
        if (strlen(mq.message) > 0) {
            displayMessage(mq.message, mq.isMention);
            mq.message[0] = '\0';
            mq.isMention = false;
            shown = true;
        }
        if (gRoomTopicChanged) {
            drawStatusBar();
            gRoomTopicChanged = false;
        }
        if (gLatencyChanged) {
            updateLatency();
            gLatencyChanged = false;
        }
        if (gUserCountChanged) {
            updateUserCount();
            gUserCountChanged = false;
        }
        if (gMentionCountChanged) {
            updateMentions();
            gMentionCountChanged = false;
        }
        if (gServerStatsChanged) {
            updateServerStats();
            gServerStatsChanged = false;
        }
        if (gNickListChanged) {
            gNickListChanged = false;
            drawNickList(); // no-op unless the sidebar is showing
        }
        // Right after a message, don't wait: more may be queued, and a burst
        // like /bbses or !list would otherwise come out 25 ms per line.
        if (od_get_input(&InputEvent, shown ? 0 : 25, GETIN_NORMAL) == FALSE) {
            continue;
        }
        if (!gIsInChat) { // check the connection status
            doPause();
            break;
        }
        key = ' ';
        bool updateInput = false;
        char pcol[4] = "";
        int endOfInput = 0;
        char tabResult[31] = "";
        if (InputEvent.EventType == EVENT_EXTENDED_KEY) {
            tabActive = false;   // any extended key invalidates an in-progress cycle
            int overfill = 0;
            time(&gLastActTm);
            switch (InputEvent.chKeyPress)
            {

            case OD_KEY_LEFT:
                if (masking) {
                    break;
                }
                user.textColor = user.textColor - 1;
                if (user.textColor < 1) {
                    user.textColor = 15;
                }
                if ((int)strlen(input) >= (int)od_control.user_screenwidth - 3) {
                    overfill = ((int)strlen(input)) - ((int)od_control.user_screenwidth - 4);
                }
                _snprintf_s(pcol, sizeof(pcol), -1, "|%02d", user.textColor);

                // Scroll the input string display if it's longer than the terminal width
                od_set_cursor(od_control.user_screen_length, 1);
                dispEmuPipe(pcol, TRUE);
                if (overfill > 0) {
                    od_disp_str(input + overfill - 1);
                }
                else {
                    od_disp_str(input);
                }
                od_printf(CHAT_CURSOR, CURSOR_COLORS[user.textColor]);
                break;

            case OD_KEY_RIGHT:
                if (masking) {
                    break;
                }
                user.textColor = user.textColor + 1;
                if (user.textColor > 15) {
                    user.textColor = 1;
                }

                if ((int)strlen(input) >= (int)od_control.user_screenwidth - 3) {
                    overfill = ((int)strlen(input)) - ((int)od_control.user_screenwidth - 4);
                }
                _snprintf_s(pcol, sizeof(pcol), -1, "|%02d", user.textColor);

                // Scroll the input string display if it's longer than the terminal width
                od_set_cursor(od_control.user_screen_length, 1);
                dispEmuPipe(pcol, TRUE);
                if (overfill > 0) {
                    od_disp_str(input + overfill - 1);
                }
                else {
                    od_disp_str(input);
                }
                od_printf(CHAT_CURSOR, CURSOR_COLORS[user.textColor]);
                break;

            case OD_KEY_DELETE: 
                // Treat the same as Backspace
                updateInput = true;
                if (strlen(input) > 0) {
                    input[strlen(input) - 1] = '\0';
                    endOfInput = endOfInput + 1;
                }
                key = 8;
                break;

            case OD_KEY_END:
                strcpy_s(input, MSG_LEN, "");
                resetInputLine();
                masking = false;
                od_printf(CHAT_CURSOR, CURSOR_COLORS[user.textColor]);
                break;

            case '\x0e':
            case OD_KEY_PGUP:
                od_set_cursor(1, 1);
                enterScrollBack(od_control.user_screen_length - 3, 0);
                // If there was something in the input buffer before entering scrollback, 
                // put it back in the input buffer. Should only be needed when pressing the
                // hotkey.
                if (strlen(input) > 0) {
                    // Scroll the input string display if it's longer than the terminal width
                    if ((int)strlen(input) >= (int)od_control.user_screenwidth - 3) {
                        overfill = ((int)strlen(input)) - ((int)od_control.user_screenwidth - 4);
                    }              
                    od_set_cursor(od_control.user_screen_length, 1);
                    _snprintf_s(pcol, sizeof(pcol), -1, "|%02d", user.textColor);
                    dispEmuPipe(pcol, TRUE);
                    if (overfill > 0) {
                        od_disp_str(input + overfill - 1);
                    }
                    else {
                        od_disp_str(input);
                    }
                    od_printf(CHAT_CURSOR, CURSOR_COLORS[user.textColor]);
                    updateBuffer((int)strlen(input));
                }
                break;

            case OD_KEY_UP:
                od_set_cursor(1, 1);
                enterScrollBack(0, 1);
                // If there was something in the input buffer before entering scrollback, 
                // put it back in the input buffer. Should only be needed when pressing the
                // hotkey.
                if (strlen(input) > 0) {
                    // Scroll the input string display if it's longer than the terminal width
                    if ((int)strlen(input) >= (int)od_control.user_screenwidth - 3) {
                        overfill = ((int)strlen(input)) - ((int)od_control.user_screenwidth - 4);
                    }                 
                    od_set_cursor(od_control.user_screen_length, 1);
                    _snprintf_s(pcol, sizeof(pcol), -1, "|%02d", user.textColor);
                    dispEmuPipe(pcol, TRUE);
                    if (overfill > 0) {
                        od_disp_str(input + overfill - 1);
                    }
                    else {
                        od_disp_str(input);
                    }
                    od_printf(CHAT_CURSOR, CURSOR_COLORS[user.textColor]);
                    updateBuffer((int)strlen(input));
                }
                gMentionCount = 0;
                updateMentions();
                break;

            case NICKLIST_KEY_UP:
                scrollNickList(-NICKLIST_SCROLL_STEP);
                break;

            case NICKLIST_KEY_DOWN:
                scrollNickList(NICKLIST_SCROLL_STEP);
                break;

            case OD_KEY_F3:
                if (strlen(previousInput) <= 0) {
                    break;
                }
                if (strlen(input) > 0) {
                    resetInputLine();
                }
                strcpy_s(input, MSG_LEN_EXT, previousInput);
                if (strlen(input) > 0) {
                    // Scroll the input string display if it's longer than the terminal width
                    if ((int)strlen(input) >= (int)od_control.user_screenwidth - 3) {
                        overfill = ((int)strlen(input)) - ((int)od_control.user_screenwidth - 4);
                    }
                    od_set_cursor(od_control.user_screen_length, 1);
                    _snprintf_s(pcol, sizeof(pcol), -1, "|%02d", user.textColor);
                    dispEmuPipe(pcol, TRUE);
                    if (overfill > 0) {
                        od_disp_str(input + overfill - 1);
                    }
                    else {
                        od_disp_str(input);
                    }
                    od_printf(CHAT_CURSOR, CURSOR_COLORS[user.textColor]);
                    updateBuffer((int)strlen(input));
                }
                break;
            }

        }
        else if (InputEvent.EventType == EVENT_CHARACTER) {            
            key = (unsigned char)InputEvent.chKeyPress;

            if (key == 0xC2) { // first byte of a UTF-8 £ (C2 A3); never typed on its own
                continue;
            }
            else if (key == 0xA3) { // Latin-1 / second byte of UTF-8
                key = 0x9C;         // British pound symbol  CP437 156
            }

            if (key != 9) { tabActive = false; }   // only a repeat TAB should leave it set
            updateInput = true;
            time(&gLastActTm);

            // Add the keystroke to the input string...            
            if (key == 13 || key == 10) {
                resetInputLine();
                masking = false;
                break;
            }
            else if (key == 18) { // CTRL+R ... do the same thing as F3 above
                int overfill = 0;
                if (strlen(previousInput) <= 0) {
                    break;
                }
                if (strlen(input) > 0) {
                    resetInputLine();
                }
                strcpy_s(input, MSG_LEN_EXT, previousInput);
                if (strlen(input) > 0) {
                    // Scroll the input string display if it's longer than the terminal width
                    if ((int)strlen(input) >= (int)od_control.user_screenwidth - 3) {
                        overfill = ((int)strlen(input)) - ((int)od_control.user_screenwidth - 4);
                    }
                    od_set_cursor(od_control.user_screen_length, 1);
                    _snprintf_s(pcol, sizeof(pcol), -1, "|%02d", user.textColor);
                    dispEmuPipe(pcol, TRUE);
                    if (overfill > 0) {
                        od_disp_str(input + overfill - 1);
                    }
                    else {
                        od_disp_str(input);
                    }
                    od_printf(CHAT_CURSOR, CURSOR_COLORS[user.textColor]);
                    updateBuffer((int)strlen(input));
                }
                continue;
            }
            else if ((key >= 32 && key <= 125) || // Allowed characters; lower ASCII minus ~
                      key == 0x9C                 // British pound symbol  CP437 156
                ) {
                if (strlen(input) <= MSG_LEN_EXT) {
                    char tmpipt[MSG_LEN_EXT] = "";
                    _snprintf_s(tmpipt, MSG_LEN_EXT, -1, "%s%c", input, key);
                    strcpy_s(input, MSG_LEN_EXT, tmpipt);
                }
            }
            else if (key == 8) { // backspace
                if (strlen(input) > 0) {
                    input[strlen(input) - 1] = '\0';
                    endOfInput = endOfInput + 1;
                }
            }
            else if (key == 27) { // ESC
                strcpy_s(input, MSG_LEN_EXT, "");
                resetInputLine();
                masking = false;
                od_printf(CHAT_CURSOR, CURSOR_COLORS[user.textColor]);
                continue;
            }
            else if (key == 9) {   // TAB - chatter name completion, cycling on repeated presses
                if (strlen(input) == 0) {
                    continue;
                }

                if (!tabActive) {
                    // Fresh completion: capture the typed portion after the last space
                    // (or start of string) as the search prefix, and remember where it
                    // starts so later cycles know what to cut back to.
                    int indexOfTabSearch = -1;
                    for (int i = (int)strlen(input); i >= 0 && input[i] != ' '; i--) {
                        if (input[i] != ' ') {
                            indexOfTabSearch = i;
                        }
                    }
                    strcpy_s(tabOriginalSearch, sizeof(tabOriginalSearch), input + indexOfTabSearch);
                    tabSearchStart = indexOfTabSearch;
                    tabMatchIndex = -1;
                }

                int searchLen = (int)strlen(tabOriginalSearch);
                EnterCriticalSection(&gChattersLock);
                if (gChatterCount > 0) {
                    for (int step = 0; step < gChatterCount; step++) {
                        int i = (tabMatchIndex + 1 + step) % gChatterCount;   // continue past wherever we left off, wrapping around
                        if (_strnicmp(tabOriginalSearch, gChattersInRoom[i], searchLen) == 0 &&
                            _stricmp(gChattersInRoom[i], user.chatterName) != 0) {
                            strcpy_s(tabResult, sizeof(tabResult), gChattersInRoom[i]);
                            tabMatchIndex = i;
                            break;
                        }
                    }
                }
                LeaveCriticalSection(&gChattersLock);

                if (strlen(tabResult) == 0) {
                    // No match at all (or no longer any match -- e.g. everyone who
                    // matched left the room mid-cycle) -- leave input untouched.
                    tabActive = false;
                    continue;
                }

                input[tabSearchStart] = '\0';
                strcat_s(input, MSG_LEN_EXT, tabResult);
                tabActive = true;
                endOfInput = endOfInput + 1;
            }
            else {
                continue;
            }
        } // Done capturing input...

        if (updateInput) { // Update the input display...
            int overfill = 0;
            if ((int)strlen(input) < ((int)od_control.user_screenwidth) - 3) {
                endOfInput += ((int)strlen(input)) - ((int)strlen(tabResult));
            }
            else {
                // determine whether the input string is longer than the terminal width,
                // so it can be displaying appropriately below
                overfill = ((int)strlen(input)) - (((int)od_control.user_screenwidth) - 4);
                endOfInput = ((int)od_control.user_screenwidth) - 1 + (key == 8 ? -1 : -2) - (((int)strlen(tabResult)) > 0 ? ((int)strlen(tabResult))-1: 0);
            }
            _snprintf_s(pcol, sizeof(pcol), -1, "|%02d", user.textColor);

            // Scroll the input string display if it's longer than the terminal width
            if (overfill > 0) {
                od_set_cursor(od_control.user_screen_length, 1);
                dispEmuPipe(pcol, TRUE);
                od_disp_str(input + overfill - 1);
            }
            od_set_cursor(od_control.user_screen_length, endOfInput);
            dispEmuPipe(pcol, TRUE);
            if (key == 8) {              // Type the backspace...
                if (strlen(input) > 0) {
                    dispEmuPipe("|08|16", TRUE);
                    od_disp_str(" \b.\b"); // ugghh... I hate this, but it works.
                }
                else {
                    od_set_cursor(od_control.user_screen_length, 1);
                }
            }
            else if (key == 9) {
                od_disp_str(tabResult);
                int newLen = (int)strlen(tabResult);
                if (tabLastResultLen > newLen) {
                    for (int i = 0; i < tabLastResultLen - newLen+1; i++) {
                        dispEmuPipe("|08|16", TRUE);
                        od_putch('\372');
                    }
                    od_set_cursor(od_control.user_screen_length, endOfInput + newLen);
                }
                tabLastResultLen = newLen;
            }
            // Just type the character that was typed...  
            else if (key >= 32 ||   // Allowed characters; lower ASCII 
                     key == 0x9C) { // Char 156 = British pound symbol  

                // mask displayed input if input string matches the following inputs:
                if ((((_strnicmp(input, "/identify ", 10) == 0 ||
                       _strnicmp(input, "/roompass ", 10) == 0 ||
                       _strnicmp(input, "/update password ", 17) == 0 ||
                       _strnicmp(input, "/roomconfig password ", 21) == 0)) ||
                      (_strnicmp(input, "/register ", 10) == 0 && countOfChars(input, ' ') < 2)) && key != 32) {
                    masking = true;
                    od_putch('*'); 
                }
                else {            // Any other character simply gets displayed as typed...
                    masking = false;
                    od_putch(key);
                }
            }
            od_printf(CHAT_CURSOR, CURSOR_COLORS[user.textColor]);
            updateBuffer((int)strlen(input));
        }
    }
}

bool enterChat() {        
    if (strlen(user.theme) == 0) {
        strcpy_s(user.theme, sizeof(user.theme), "default.ans");
    }
    gNickListVisible = user.showNicks;
    loadTheme();  
    loadTwits();
    od_disp_emu("\x1b[?25l", TRUE); // disable the blinking cursor.. don't need it since we're going to make our own..
    od_clr_scr();    

    // get the sysop name from config in case the one OpenDoors pulls from the dropfile is "Sysop" or blank.
    char sysopName[50] = "";
    strcpy_s(sysopName, sizeof(sysopName), (_stricmp(od_control.sysop_name, "sysop")==0 || strlen(od_control.sysop_name)==0) ? cfg.sys : od_control.sysop_name);
    stripPipeCodes(sysopName);
    removeNonAlphanumeric(sysopName); // make sure the name only contains alphanumeric characters, and no silliness
    strcpy_s(gRoom, sizeof(gRoom), user.defaultRoom);

    gScrollBack = malloc(50);
    strcpy_s(gScrollBack, 50, "|15 * * * TOP OF SCROLLBACK * * *|07\n");
    gMentions = malloc(50);
    strcpy_s(gMentions, 50, "|15 * * * MENTIONS * * *|07\n");

    int iResult;
    struct addrinfo* mhResult = NULL, * ptrMh = NULL, mrcHost;

    // Start with the sidebar the way the user last left it, as long as this
    // terminal is wide enough for it. (A too-narrow terminal just doesn't show it;
    // the saved preference is left alone for the next time they're on a wider one.)
    gNickListVisible = user.showNicks && ((int)od_control.user_screenwidth >= NICKLIST_MIN_SCREEN_WIDTH);
    drawStatusBar();
    gNickListScroll = 0;
    drawNickList(); // no-op unless the sidebar is showing
    displayMessage("Starting up...", false);
#if defined(WIN32) || defined(_MSC_VER)    
    WSADATA wsaData;
    iResult = WSAStartup(MAKEWORD(2, 2), &wsaData);
    if (iResult != 0) {
        displayMessage("WSAStartup failed", false);
        writeToLog("WSAStartup failed", PROGRAM, od_control.user_handle);
        doPause();
        return false;
    } 
    ZeroMemory(&mrcHost, sizeof(mrcHost));
#else
    memset(&mrcHost, 0, sizeof mrcHost);
#endif
    mrcHost.ai_family = AF_UNSPEC;
    mrcHost.ai_socktype = SOCK_STREAM;
    mrcHost.ai_protocol = IPPROTO_TCP;
    iResult = getaddrinfo("localhost", cfg.port, &mrcHost, &mhResult);
    if (iResult != 0) {
        displayMessage("getaddrinfo failed", false);
        writeToLog("getaddrinfo failed", PROGRAM, od_control.user_handle);
#if defined(WIN32) || defined(_MSC_VER)  
        WSACleanup();
#endif
        doPause();
        return false;
    }

    for (ptrMh = mhResult; ptrMh != NULL; ptrMh = ptrMh->ai_next) {
        mrcSock = socket(ptrMh->ai_family, ptrMh->ai_socktype, ptrMh->ai_protocol);
        if (mrcSock == INVALID_SOCKET) {
#if defined(WIN32) || defined(_MSC_VER)  
            WSACleanup();
#endif
            doPause();
            return false;
        }
        iResult = connect(mrcSock, ptrMh->ai_addr, (int)ptrMh->ai_addrlen);
        if (iResult == SOCKET_ERROR) {
            closesocket(mrcSock);
            mrcSock = INVALID_SOCKET;
            continue;
        }
        break;
    }
    freeaddrinfo(mhResult);

    if (mrcSock == INVALID_SOCKET) {
        displayMessage("Unable to connect to bridge", false);
        writeToLog("Unable to connect to bridge", PROGRAM, od_control.user_handle);
#if defined(WIN32) || defined(_MSC_VER)  
        WSACleanup();
#endif
        doPause();
        return false;
    }
    if (sendCmdPacket(&mrcSock, "IAMHERE", "")) {
        gIsInChat = true;
        od_sleep(20);
    }

    // Client connection to the Bridge has been established a this point.
    //
    // 2 threads:
    //
    //  - Incoming one to listen to messages from the Bridge, and place them in the chat window.
#if defined(WIN32) || defined(_MSC_VER)   
    DWORD incomingThreadID;
    HANDLE hIncoming = CreateThread(NULL, 0, handleIncomingMessages, NULL, 0, &incomingThreadID);
#else
	pthread_t incomingThreadID;
    pthread_create(&incomingThreadID, NULL, handleIncomingMessages, NULL);
#endif
    time(&gLastActTm);

    for (int i = 0; i < ((int)od_control.user_screen_length) - 3; i++) {
        addToScrollBack(" ", 0); // add a screen's worth of lines to the top
    }

    // Send some initial packets to the server...
    //
    sendCmdPacket(&mrcSock, "motd", "");
    od_sleep(20);

    char termsize[15] = "";
    _snprintf_s(termsize, sizeof(termsize), -1, "%dx%d", od_control.user_screenwidth, od_control.user_screen_length);
    sendCmdPacket(&mrcSock, "TERMSIZE:", termsize);    
    od_sleep(20);

    if (strlen(sysopName) > 0 && od_control.user_security > 0) {
        char bbsmeta[100] = "";
        _snprintf_s(bbsmeta, sizeof(bbsmeta), -1, " SecLevel(%d) SysOp(%s)", od_control.user_security, sysopName);
        sendCmdPacket(&mrcSock, "BBSMETA:", bbsmeta);
        od_sleep(20);
    }

    if (strlen(gUserIP) > 0 && strcmp(gUserIP, "127.0.0.1") != 0) {
        sendCmdPacket(&mrcSock, "USERIP:", gUserIP);
        od_sleep(20);
    }

    // Announce user and place user into room after initial packets
    //
    sendMsgPacket(&mrcSock, "NOTME", "", "", user.joinMessage);
    od_sleep(20);
    sendCmdPacket(&mrcSock, "NEWROOM::", gRoom);
    od_sleep(20);

    char previousInput[MSG_LEN_EXT] = "";
    // Loop to get input from the user, and send it over the Bridge.
    while (gIsInChat) {
        char input[MSG_LEN_EXT] = "";
        updateBuffer(0);
        resetInputLine();
        od_printf(CHAT_CURSOR, CURSOR_COLORS[user.textColor]);

        doChatRoutines(input, previousInput); // capture user input and keep chat display updated
        strcpy_s(previousInput, sizeof(previousInput), input); // store it to be recalled if needed

        if (strlen(input) == 0) { // do nothing on blank entry
            continue;
        }

        if (input[0] == '/') {
            char cmd[15] = "";
            char params[MSG_LEN_EXT] = "";
            int spcidx = indexOfChar(input, ' ');

            if (spcidx > 0) {
                strncpy_s(cmd, sizeof(cmd), input + 1, spcidx - 1);
                strncpy_s(params, sizeof(params), input + spcidx + 1, strlen(input));
            }
            else {
                strncpy_s(cmd, sizeof(cmd), input + 1, 14);
            }
            processUserCommand(cmd, params);
        }
        else {
            char prefix[80] = "";
            _snprintf_s(prefix, sizeof(prefix), -1, "%s |%02d", gDisplayChatterName, user.textColor);
            sendChatMessage("", "", gRoom, prefix, input);
        }
    }
    displayMessage("Exiting...", false);

    // cleanup
    shutdown(mrcSock, SD_SEND);
    closesocket(mrcSock);
#if defined(WIN32) || defined(_MSC_VER)  
    WSACleanup();
#endif
    free(gScrollBack);
    free(gMentions);
    gMentionCount=0;
    strcpy_s(gRoom, sizeof(gRoom), "");
    strcpy_s(gTopic, sizeof(gTopic), "");
    od_disp_emu("\x1b[?25h", TRUE); // re-enable the blinking cursor..
    return true;
}

void displayTimeWarning(char* str) {
    char wrn[80] = "";
    strncpy_s(wrn, sizeof(wrn), (str), -1);
    if (gIsInChat) {
        removeChar(wrn, '\r');
        removeChar(wrn, '\n');
        displayMessage(wrn, false);
    }
    else {
        od_set_cursor(15, 29);
        od_printf(wrn);
    }
}

int main(int argc, char** argv)
{
    bool skipmenu = false;
    bool exit = false;
    int userNumber = -1;
    od_control.od_default_personality = PER_OD_ONEROW;
    od_parse_cmd_line(argc, argv);

    for (int i = 0; i < argc; i++) {
        if (_strnicmp(argv[i], "-IP", 3) == 0) {
            strcpy_s(gUserIP, sizeof(gUserIP), argv[i] + 3);
        }

        // Take options to specify local columns (LCOLS) and local rows (LROWS), in local mode only
        if (_strnicmp(argv[i], "-LCOLS", 6) == 0 && od_control.od_force_local) {
            od_control.user_screenwidth = atoi(argv[i] + 6);
        }
        if (_strnicmp(argv[i], "-LROWS", 6) == 0 && od_control.od_force_local) {
            od_control.user_screen_length = atoi(argv[i] + 6);
        }

        if (_stricmp(argv[i], "-SKIPMENU") == 0) {
            skipmenu = true;
        }

        if (_stricmp(argv[i], "-NOTIMEOUT") == 0) {
            gNoTimeout = true;
        }
    }

    od_control.od_page_pausing = false;
    od_control.od_disable |= DIS_NAME_PROMPT; // Disable the local user name prompt; it doesn't work.. always results in "Sysop"
    od_control.od_time_msg_func = displayTimeWarning;
    strcpy_s(od_control.od_prog_name, sizeof(od_control.od_prog_name), TITLE);
    _snprintf_s(od_control.od_prog_version, sizeof(od_control.od_prog_version), -1, "v%s", UMRC_VERSION);
    strcpy_s(od_control.od_prog_copyright, sizeof(od_control.od_prog_copyright), YEAR_AND_AUTHOR);

#if defined(WIN32) || defined(_MSC_VER)
    InitializeCriticalSection(&gChattersLock);
    InitializeCriticalSection(&gScrollLock);
#else
    {   // Code that already holds gScrollLock takes it again (queueIncomingMessage() -> displayMessage() ->
        // addToScrollBack()), so it must be recursive, as a Windows CRITICAL_SECTION already is.
        pthread_mutexattr_t attr;
        pthread_mutexattr_init(&attr);
        pthread_mutexattr_settype(&attr, PTHREAD_MUTEX_RECURSIVE);
        pthread_mutex_init(&gScrollLock, &attr);
        pthread_mutexattr_destroy(&attr);
    }
#endif

    od_init();

    if (loadData(&cfg, CONFIG_FILE) != 0) {
        od_printf("Invalid config. Run setup.\r\n");
        od_exit(-1, FALSE);
    }

    od_control.od_inactivity = 0;
    od_control.od_maxtime = 0;    
    od_clr_scr();

    userNumber = od_control.user_num;
    if (od_control.od_force_local) {
        od_printf("`bright yellow`***`bright white`LOCAL MODE`bright yellow`***``\r\n\r\n");
        strcpy_s(user.chatterName, sizeof(user.chatterName), od_control.user_name);
        gNoTimeout = true;
    }
    else {
        strcpy_s(user.chatterName, sizeof(user.chatterName), strlen(od_control.user_handle) > 0 ? od_control.user_handle : od_control.user_name);
    }
    replaceChar(user.chatterName, ' ', '_'); // spaces are disallowed; replace with underscores
    removeChar(user.chatterName, '~'); // tildes are disallowed; strip them out
    strcpy_s(gFromSite, sizeof(gFromSite), cfg.name);
    removeChar(gFromSite, '~');
    stripPipeCodes(gFromSite);
    // Spaces must be replaced by _[underscore / chr(95)] when sent to server
    for (int i = 0; i < (int)strlen(gFromSite); i++) {
        if (gFromSite[i] == ' ') {
            gFromSite[i] = '_';
        }
    }
    if (strlen(gFromSite) > 30) {
        gFromSite[30] = '\0';
    }
    char userFileName[36] = "";
    strcpy_s(userFileName, sizeof(userFileName), user.chatterName);
    cleanUpFilename(userFileName); 
    _snprintf_s(gUserDataFile, sizeof(gUserDataFile), -1, "%s%c%s.dat", USER_DATA_DIR, PATH_SEP, userFileName);
    _snprintf_s(gTwitFile, sizeof(gTwitFile), -1, "%s%c%s.twit", USER_DATA_DIR, PATH_SEP, userFileName);

#if defined(WIN32) || defined(_MSC_VER)  
    DWORD attributes = GetFileAttributesA(USER_DATA_DIR);
    if (!(attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY))) {
        CreateDirectory(USER_DATA_DIR,NULL);
    }
#else
    struct stat st ={0};
    if (stat(USER_DATA_DIR, &st)==-1) {
        mkdir(USER_DATA_DIR, 0700);
    }
#endif

    if (loadUser(&user, gUserDataFile) != 0) {

        // set some defaults for the new user
        user.userNumber = userNumber;
        user.chatSounds = false;                               
        user.textColor = 7;
        user.chatterNamePrefixFgColor = 8;
        user.chatterNamePrefixBgColor = 16;
        user.chatterNameFgColor = 7;
        user.chatterNameBgColor = 16;
        strcpy_s(user.defaultRoom, sizeof(user.defaultRoom), DEFAULT_ROOM);
        stripPipeCodes(user.defaultRoom);
        user.showNicks = false;

        // Reserved words
        // Usernames: SERVER, CLIENT and NOTME must be blacklisted 
        // from being used as BBS users in the client
        if (_stricmp(user.chatterName, "SERVER") == 0 ||
            _stricmp(user.chatterName, "CLIENT") == 0 ||
            _stricmp(user.chatterName, "NOTME") == 0) {
            // replace it with a generic SAFE name
            _snprintf_s(user.chatterName, sizeof(user.chatterName), -1, "User_%d", user.userNumber);
        }

        od_printf("`bright white`Welcome to %s!``\r\n", TITLE);
        printDivider();
        od_printf("Looks like you're new here, %s.\r\n\r\n\r\n", user.chatterName);
        od_printf("``First things first...\r\n\r\nIs \"`bright white`%s``\" the name you want to use in chat? (Y/N) > ", user.chatterName);
        if (od_get_answer("YN") == 'N') {
            bool namevalid = false;
            char newchatname[36] = "";
            od_printf("``\r\n\r\nOK, what shall your chat name be?\r\n`bright black`Don't use pipe codes or anything here. We'll cover that shortly.`` \r\n\r\n> ");
            do {
                getInputString(newchatname, 36, 32, 127);
                if (strchr(newchatname, ' ') != NULL || strchr(newchatname, '~') != NULL) {
                    replaceChar(newchatname, ' ', '_'); // spaces are disallowed; replace with underscores
                    removeChar(newchatname, '~'); // tildes are disallowed; strip them out
                }

                if (strstr(newchatname, "|") != NULL) {
                    od_printf("``\r\n\r\nAs I said, don't get cute with pipe codes.\r\nJust use alphas and/or numerics here.`` \r\n\r\n> ");
                    namevalid = false;
                }
                else if (strlen(newchatname) != 0) { 
                    namevalid = true;
                }

                if (namevalid == true) {
                    od_printf("\r\n\r\nBe known as %s? (Y/N) > ", newchatname);
                    if (od_get_answer("YN") == 'N') {
                        namevalid = false;
                        od_printf("``\r\n\r\nOK, try again:`` \r\n\r\n> ");
                    }
                }

            } while (!namevalid);

            strcpy_s(user.chatterName, sizeof(user.chatterName), newchatname);
            od_printf("`bright white`\r\n\r\nOK, you will be known as `bright green`%s`bright white` while in chat!``\r\n\r\n", user.chatterName);
        }
        else {
            od_printf("`bright white`\r\n\r\nOK, we'll leave it as-is!``\r\n\r\n");
        }

        od_printf("``If you ever change your mind, your sysop will need to `bright white`reset`` your uMRC settings.``\r\n\r\n");
        defaultDisplayName();
        _snprintf_s(user.joinMessage, sizeof(user.joinMessage), -1, DEFAULT_JOIN_MSG, user.chatterName);
        _snprintf_s(user.exitMessage, sizeof(user.exitMessage), -1, DEFAULT_EXIT_MSG, user.chatterName);

        if (saveUser(&user, gUserDataFile) != -1) {
            od_printf("We've gone ahead set some default options for you. You can go ahead and\r\ncustomize them now.\r\n\r\n");
            printDivider();
            doPause();
            _snprintf_s(gDisplayChatterName, sizeof(gDisplayChatterName), -1, "|%02d|%02d%c|%02d|%02d%s%s", user.chatterNamePrefixFgColor, user.chatterNamePrefixBgColor, user.chatterNamePrefix, user.chatterNameFgColor, user.chatterNameBgColor, user.chatterName, user.chatterNameSuffix);
            enterChatterSettings("main menu");
        }
    }
    else {
        _snprintf_s(gDisplayChatterName, sizeof(gDisplayChatterName), -1, "|%02d|%02d%c|%02d|%02d%s%s", user.chatterNamePrefixFgColor, user.chatterNamePrefixBgColor, user.chatterNamePrefix, user.chatterNameFgColor, user.chatterNameBgColor, user.chatterName, user.chatterNameSuffix);
    }

    if (strlen(user.theme) == 0) {
        strcpy_s(user.theme, sizeof(user.theme), "default.ans");
    }
    loadTheme();

    char bbses[6] = "", rooms[6] = "", users[6] = "", activity[2] = "";
    char mrcStTm[30] = "";
    FILE* mrcstats;

    if (skipmenu) {
#if defined(WIN32) || defined(_MSC_VER)  
        fopen_s(&mrcstats, MRC_STATS_FILE, "r");
#else
        mrcstats = fopen(MRC_STATS_FILE, "r");
#endif
        if (mrcstats != NULL) {
            char stats[30] = "";
            fgets(stats, 30, mrcstats);
            char** stat;
            int statCount = split(stats, ' ', &stat);
            if (statCount >= 4) {
                strcpy_s(bbses, sizeof(bbses), stat[0]);
                strcpy_s(rooms, sizeof(rooms), stat[1]);
                strcpy_s(users, sizeof(users), stat[2]);
                strcpy_s(activity, sizeof(activity), stat[3]);
                gBBSes = atoi(bbses);
                gRooms = atoi(rooms);
                gUsers = atoi(users);
                gActivity = atoi(activity);
            }
            fclose(mrcstats);
            freeSplitResult(stat, statCount);
        }
        enterChat();
        saveUser(&user, gUserDataFile);
        od_clr_scr();
        od_exit(0, FALSE);
    }

    // Main menu .........................................
    //
    while (!exit) {

        od_clr_scr();
#if defined(WIN32) || defined(_MSC_VER)  
        displayFile("screens\\intro.ans", false);
        fopen_s(&mrcstats, MRC_STATS_FILE, "r");
#else
        displayFile("screens/intro.ans", false);
        mrcstats = fopen(MRC_STATS_FILE, "r");
#endif
        if (mrcstats != NULL) {
            char stats[30] = "";
            fgets(stats, 30, mrcstats);
            char** stat;
            int statCount = split(stats, ' ', &stat);
            if (statCount >= 4) {
                strcpy_s(bbses, sizeof(bbses), stat[0]);
                strcpy_s(rooms, sizeof(rooms), stat[1]);
                strcpy_s(users, sizeof(users), stat[2]);
                strcpy_s(activity, sizeof(activity), stat[3]);
                gBBSes = atoi(bbses);
                gRooms = atoi(rooms);
                gUsers = atoi(users);
                gActivity = atoi(activity);
            }
            fclose(mrcstats);
            freeSplitResult(stat, statCount);
        }

        struct stat file_stat;
        if (stat(MRC_STATS_FILE, &file_stat) == 0) {
#if defined(WIN32) || defined(_MSC_VER)  
            ctime_s(mrcStTm, 30, &file_stat.st_mtime);
#else
            strcpy_s(mrcStTm, sizeof(mrcStTm), ctime(&file_stat.st_mtime));
#endif
            removeChar(mrcStTm, '\n');
        }

        od_set_cursor(3, 25);
        od_printf("`bright white`%s for %s ``v%s", "Universal Multi-Relay Chat", PLATFORM, UMRC_VERSION);
        od_set_cursor(5, 25);
        od_printf("`bright black`MRC Host: `magenta`%s", cfg.host);
        od_set_cursor(6, 25);
        od_printf("`bright black`Protocol Version: `magenta`%s", PROTOCOL_VERSION);
        od_set_cursor(6, 65);
        od_printf("%s", cfg.ssl ? "`green`SSL ENABLED``" : "");
        od_set_cursor(9, 25);
        od_printf("`bright white`(`bright magenta`C`bright white`) `white`Enter `bright white`c`white`hat!");
        od_set_cursor(10, 25);
        od_printf("`bright white`(`bright magenta`S`bright white`) `white`Chatter `bright white`s`white`ettings");
        od_set_cursor(11, 25);
        od_printf("`bright white`(`bright magenta`I`bright white`) `white`Read `bright white`I`white`nstructions");
        od_set_cursor(13, 25);
        od_printf("`bright white`(`bright green`Q`bright white`) `bright white`Q`white`uit to `bright white`");
        dispEmuPipe(cfg.name, TRUE); // display the bbs name it all its pipe code colorful glory :P

        time_t curtime;
        time(&curtime);

        od_set_cursor(18, 25);
        od_printf("`white`MRC Stats as of `bright green`%s`white`:", mrcStTm);
        od_set_cursor(20, 30);
        od_printf("`bright black`State``: `bright white`%s", curtime - file_stat.st_mtime <= 60 ? "`bright green`ONLINE``" : "`gray`OFFLINE``");
        od_set_cursor(21, 30);
        od_printf("`bright black`BBSes``: `bright white`%s", bbses);
        od_set_cursor(22, 30);
        od_printf("`bright black`Rooms``: `bright white`%s", rooms);
        od_set_cursor(21, 45);
        od_printf("`bright black`   Users``: `bright white`%s", users);
        od_set_cursor(22, 45);
        od_printf("`bright black`Activity``: `bright white`");
        od_disp_emu(ACTIVITY[gActivity], TRUE);
        
        od_set_cursor(14, 29);
        od_printf("`white`Make a selection `bright black`(`bright blue`C`white`,`bright blue`S`white`,`bright blue`I`white`,`bright blue`Q`bright black`)");

        switch (od_get_answer("CSITQ")) {
        case 'C':
            enterChat();
            saveUser(&user, gUserDataFile);
            break;

        case 'S':
            enterChatterSettings("main menu");
            break;

        case 'I':

            od_clr_scr();
#if defined(WIN32) || defined(_MSC_VER)  
            displayFile("screens\\help.txt", true);
#else
            displayFile("screens/help.txt", true);
#endif
            doPause();
            break;

        case 'T':
            od_clr_scr();
            printDivider();
            od_printf("`` ChatterName:          `bright white`%s``", user.chatterName);
            od_printf("\r\n`` DisplayChatterName:   "); dispEmuPipe(gDisplayChatterName, true);
            od_printf("\r\n`` FromSite:             `bright white`%s``", gFromSite);
            od_printf("\r\n`` user_num:             `bright white`%d``", od_control.user_num);
            od_printf("\r\n`` user_name:            `bright white`%s``", od_control.user_name);
            od_printf("\r\n`` UserIP:               `bright white`%s``", gUserIP);
            od_printf("\r\n`` user_handle:          `bright white`%s``", od_control.user_handle);
            od_printf("\r\n`` user_security:        `bright white`%d``", od_control.user_security);
            od_printf("\r\n`` user_timelimit:       `bright white`%d``", od_control.user_timelimit);
            od_printf("\r\n`` user_ansi:            `bright white`%d``", od_control.user_ansi);
            od_printf("\r\n`` user_screen_length:   `bright white`%d``", od_control.user_screen_length);
            od_printf("\r\n`` user_screenwidth:     `bright white`%d``", od_control.user_screenwidth);
            od_printf("\r\n`` sysop_name:           `bright white`%s``", od_control.sysop_name);
            od_printf("\r\n`` sysop_name (cfg.sys): `bright white`%s``", cfg.sys);
            od_printf("\r\n`` system_name:          `bright white`%s``", od_control.system_name);
            od_printf("\r\n`` od_force_local:       `bright white`%d``", od_control.od_force_local);
            od_printf("\r\n`` last code change:     `bright white`%s``", LAST_CODE_CHANGE);
            od_printf("\r\n`` compiled date/time:   `bright white`%s %s``", __DATE__, __TIME__);
            od_printf("\r\n");
            printDivider();
            od_printf("This screen is for testing and troubleshooting purposes.\r\n");
            od_printf("Include this screen when posting a GitHub issue.\r\n");
            doPause();
            //od_clr_scr();
            //printDivider();
            //od_printf("\r\n");
            //printDivider();
            //doPause();
            break;

        case 'Q':
            exit = true;
            break;
        }
    }
    	
    od_clr_scr();
	od_exit(0, FALSE);
}
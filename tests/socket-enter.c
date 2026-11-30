/* Exercise the transport parser in the bundled OpenDoors archive directly.
 * These are private OpenDoors entry points, declared here to avoid requiring
 * a separate OpenDoors source checkout when checking the shipped library.
 */
#include <stdio.h>
#include <stdlib.h>
#include <sys/socket.h>
#include <unistd.h>
#include "../umrc-client/OpenDoor.h"

typedef void *tPortHandle;
extern int ODComAlloc(tPortHandle *port);
extern int ODComSetPreferredMethod(tPortHandle port, int method);
extern int ODComOpenFromExistingHandle(tPortHandle port, DWORD_PTR handle);
extern int ODComGetByte(tPortHandle port, char *key, BOOL wait);
extern int ODComFree(tPortHandle port);

static void check(int condition, const char *message)
{
    if (!condition) {
        fprintf(stderr, "%s\n", message);
        exit(1);
    }
}

static void send_bytes(int fd, const char *bytes, size_t length)
{
    check(write(fd, bytes, length) == (ssize_t)length, "write failed");
}

static void expect_key(tPortHandle port, unsigned char expected)
{
    char key = 0;
    check(ODComGetByte(port, &key, FALSE) == 0,
          "input was held waiting for another byte");
    check((unsigned char)key == expected, "unexpected input byte");
}

int main(void)
{
    int sockets[2];
    tPortHandle port;
    char key = 0;
    check(socketpair(AF_UNIX, SOCK_STREAM, 0, sockets) == 0, "socketpair failed");
    check(ODComAlloc(&port) == 0, "ODComAlloc failed");
    /* kComMethodTelnetSocket = 7, selected for DOOR32 socket connections. */
    check(ODComSetPreferredMethod(port, 7) == 0, "method selection failed");
    check(ODComOpenFromExistingHandle(port, sockets[1]) == 0, "open failed");

    send_bytes(sockets[0], "\r", 1);
    expect_key(port, '\r');
    check(ODComGetByte(port, &key, FALSE) != 0, "duplicate Enter");
    send_bytes(sockets[0], "A\r\rB", 4);
    expect_key(port, 'A');
    expect_key(port, '\r');
    expect_key(port, '\r');
    expect_key(port, 'B');

    /* Coalesced CRLF and CR-NUL must each produce one Enter. */
    send_bytes(sockets[0], "\r\nC\r\0D", 6);
    expect_key(port, '\r');
    expect_key(port, 'C');
    expect_key(port, '\r');
    expect_key(port, 'D');

    /* The suffix may arrive in a later read, including across an idle poll. */
    send_bytes(sockets[0], "\r", 1);
    expect_key(port, '\r');
    check(ODComGetByte(port, &key, FALSE) != 0, "duplicate Enter after idle");
    send_bytes(sockets[0], "\nE", 2);
    expect_key(port, 'E');
    send_bytes(sockets[0], "\r", 1);
    expect_key(port, '\r');
    send_bytes(sockets[0], "\0F", 2);
    expect_key(port, 'F');

    /* Preserve negotiation filtering, escaped IAC, and standalone LF. */
    send_bytes(sockets[0], "\xff\xfb\x01G\xff\xff\n", 7);
    expect_key(port, 'G');
    expect_key(port, 255);
    expect_key(port, '\n');
    check(ODComGetByte(port, &key, FALSE) != 0, "unexpected trailing input");
    check(ODComFree(port) == 0, "free failed");
    close(sockets[0]);
    puts("socket Enter regression checks passed");
    return 0;
}

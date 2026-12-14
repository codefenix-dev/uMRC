/*
 
 uMRC Bridge

 This program maintains a TCP/IP connection between the BBS PC and the MRC
 host. It's responsible for passing message traffic between the MRC host and 
 all uMRC Client instances running on the BBS PC, so it must be running 
 continuously in order to use uMRC Client.

 


 */


#if defined(WIN32) || defined(_MSC_VER)
#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>
//#include <sys/timeb.h>
#pragma comment (lib, "Ws2_32.lib")
#pragma comment (lib, "Mswsock.lib")
#pragma comment (lib, "AdvApi32.lib")
#pragma comment (lib, "Crypt32.lib")
#if defined(__x86_64__) || defined(_M_X64)
#pragma comment(lib, "../lib/x64/ssl.lib") 
#pragma comment(lib, "../lib/x64/crypto.lib")
#elif defined(i386) || defined(__i386__) || defined(__i386) || defined(_M_IX86)
#pragma comment(lib, "../lib/x86/ssl.lib") 
#pragma comment(lib, "../lib/x86/crypto.lib")
#endif
#else
#include <pthread.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <netdb.h>
#include <arpa/inet.h>
#include <sys/time.h>    
typedef uint32_t  DWORD;
#endif

#include <time.h>

#include "../common/common.h"
#include "openssl/ssl.h"
#include "openssl/err.h"
#include "openssl/x509v3.h"

#define PROGRAM "umrc-bridge"
#define OK "|10OK|07\r\n"

#pragma region GLOBALS

bool gVerboseLogging = false;
bool gConnectionIsDown = true;
bool gReconnect = false;
bool gHasConnected = false;
int gRetry = 0;
char gFromSite[140] = "";
char gProcessID[8] = "";
char gHash[65] = "";

#define DEFAULT_MAX_RETRIES 0
#define DEFAULT_RETRY_WAIT_SECONDS 5

SOCKET mrcHostSock = INVALID_SOCKET;

struct client {
	SOCKET sock;
	char chatter[36];
};
struct client clients[MAX_CLIENTS];

struct pClientProc {
    SOCKET pSock;
    int pClientSlot;
};
struct settings cfg;

bool usingSSL = false;
bool skipSSLcertCheck = false;
SSL* mrcHostSsl = NULL;
SSL_CTX* ctx = NULL;

// latency tracking
#define MAX_LATENCIES 50
int64_t gLatency;
struct latencyTracker {
    int packetSum;
    int packetLen;
    int64_t timeSent;
    bool isStats;
};
struct latencyTracker lt[MAX_LATENCIES];

#pragma endregion




int calculate_sha256_of_file(const char* filepath, char* output_hex_buf, size_t output_hex_buf_size) {
	FILE* file;
#if defined(WIN32) || defined(_MSC_VER)
	fopen_s(&file, filepath, "rb");
#else
	file = fopen(filepath, "rb");
#endif
    if (!file) {
        return -1;
    }

    EVP_MD_CTX* mdctx = EVP_MD_CTX_new();
    if (!mdctx) {
        fclose(file);
        return -1;
    }

    if (EVP_DigestInit_ex(mdctx, EVP_sha256(), NULL) != 1) {
        EVP_MD_CTX_free(mdctx);
        fclose(file);
        return -1;
    }

    unsigned char buffer[4096];
    size_t bytes_read;
    while ((bytes_read = fread(buffer, 1, 4096, file)) > 0) {
        if (EVP_DigestUpdate(mdctx, buffer, bytes_read) != 1) {
            EVP_MD_CTX_free(mdctx);
            fclose(file);
            return -1;
        }
    }

    unsigned char hash[EVP_MAX_MD_SIZE];
    unsigned int hash_len;
    if (EVP_DigestFinal_ex(mdctx, hash, &hash_len) != 1) {
        EVP_MD_CTX_free(mdctx);
        fclose(file);
        return -1;
    }

    // hash_len*2 hex characters plus a NUL terminator must fit in the
    // caller's actual buffer -- checked against output_hex_buf_size (passed
    // in explicitly by the caller), not sizeof(output_hex_buf), which would
    // only ever measure the pointer itself here, not the real destination.
    if (((size_t)hash_len * 2) + 1 > output_hex_buf_size) {
        EVP_MD_CTX_free(mdctx);
        fclose(file);
        return -1;
    }

    // Convert raw binary hash to hex string
    for (unsigned int i = 0; i < hash_len; i++) {
        _snprintf_s(output_hex_buf + (i * 2), output_hex_buf_size - (i * 2), -1, "%02x", hash[i]);
    }
    output_hex_buf[hash_len * 2] = '\0';
    EVP_MD_CTX_free(mdctx);
    fclose(file);
    return 0;
}

int64_t currentTimeMillis() {
#if defined(WIN32) || defined(_MSC_VER)  
    FILETIME ft;
    GetSystemTimeAsFileTime(&ft);
    uint64_t ts = ((uint64_t)ft.dwHighDateTime << 32) | ft.dwLowDateTime;
    return (ts / 10000) - 11644473600000ULL;
#else
    struct timeval time;
    gettimeofday(&time, NULL);
    int64_t s1 = (int64_t)(time.tv_sec) * 1000;
    int64_t s2 = (time.tv_usec / 1000);
    return s1 + s2;
#endif
}

char* getDateTimeStamp() {
    char tm_str[41] = "";
    time_t rawtime;
    time(&rawtime);
#if defined(WIN32) || defined(_MSC_VER)  
    struct tm timeinfo; 
    localtime_s(&timeinfo, &rawtime);
#else
    struct tm *timeinfo;
    timeinfo = localtime(&rawtime);
#endif

    _snprintf_s(tm_str, sizeof(tm_str), -1, "|07[|10%d/%02d/%02d %02d:%02d:%02d|07] ",
#if defined(WIN32) || defined(_MSC_VER)  
        timeinfo.tm_year + 1900,
        timeinfo.tm_mon + 1,
        timeinfo.tm_mday,
        timeinfo.tm_hour,
        timeinfo.tm_min,
        timeinfo.tm_sec);
#else
        timeinfo->tm_year + 1900,
        timeinfo->tm_mon + 1,
        timeinfo->tm_mday,
        timeinfo->tm_hour,
        timeinfo->tm_min,
        timeinfo->tm_sec);
#endif
    return _strdup(tm_str);
}

void printDateTimeStamp() {
    char* ts = getDateTimeStamp();
    printPipeCodeString(ts);
    free(ts);
}

/**
 * Returns the sum of the character values in a string.
 * Used for latency tracking, to help identify the matching
 * inbound packet for the last outbound packet.
 */
int packetSum(const char* str) {
    int sum = 0;
    for (int i = 0; i < (int)strlen(str); i++) {
        sum = sum + str[i];
    }
    return sum;
}

/**
 * Clears all captured structs for latency tracking.
 */
void initializeLt() {
    for (int j = 0; j < MAX_LATENCIES; j++) {
        lt[j].packetSum = -1;
        lt[j].packetLen = -1;
        lt[j].timeSent = -1;
        lt[j].isStats = false;
    }
}

#if !defined(WIN32) && !defined(_MSC_VER)
int WSAGetLastError() {
    return errno;
}
#endif

/**
 * Sends SERVER command to the MRC host.
 */ 
bool sendCmdPacket(char* fromRoom, char* msgExt, const char* cmd, const char* cmdArg) {
    int iResult;
    char cmdstr[MSG_LEN] = "";
    char packet[PACKET_LEN] = "";
    char logstring[512] = "";
    if (strlen(cmdArg) > 0) {
        _snprintf_s(cmdstr, MSG_LEN, -1, cmd, cmdArg);
    }
    else {
        strcpy_s(cmdstr, MSG_LEN, cmd);
    }
    char* tmppkt = createPacket("CLIENT", gFromSite, fromRoom, "SERVER", msgExt, "", cmdstr);
    strcpy_s(packet, PACKET_LEN, tmppkt);
    free(tmppkt);

    if (gVerboseLogging) {
        _snprintf_s(logstring, sizeof(logstring), -1, "sendCmdPacket \"%s\" to host", packet);
        removeChar(logstring, '\n');
        printDateTimeStamp();
        puts(logstring);
        writeToLog(logstring, PROGRAM, "");
    }    
    iResult = usingSSL ? SSL_write(mrcHostSsl, packet, (int)strlen(packet)) : send(mrcHostSock, packet, (int)strlen(packet), 0);
    Sleep(10);

    if (iResult == SOCKET_ERROR) {
        _snprintf_s(logstring, sizeof(logstring), -1, "sendCmdPacket failed with error: %d", usingSSL ? SSL_get_error(mrcHostSsl, iResult) : WSAGetLastError());
        printDateTimeStamp();        
        puts(logstring);
        writeToLog(logstring, PROGRAM, "");
        return false;
    } else {
        for (int i = 0; i < MAX_LATENCIES; i++) {
            if (lt[i].packetSum == -1 && lt[i].packetLen == -1) {
                lt[i].packetSum = packetSum(packet);
                lt[i].packetLen = (int)strlen(packet);
                lt[i].timeSent = currentTimeMillis();
                lt[i].isStats = strcmp(cmd, "STATS") == 0 ? true : false;
                break;
            }
        }
        return true;
    }
}

/**
 * Sends a chat message to the MRC host.
 */ 
bool sendMsgPacket(char* fromUser, char* fromSite, char* fromRoom, char* toUser, char* msgExt, char* toRoom, char* body) {
    int iResult;
    char packet[PACKET_LEN] = "";
    char logstring[512] = "";
    char* tmppkt = createPacket(fromUser, fromSite, fromRoom, toUser, msgExt, toRoom, body);
    strcpy_s(packet, PACKET_LEN, tmppkt);
    free(tmppkt);
    
    if (gVerboseLogging) {
        _snprintf_s(logstring, sizeof(logstring), -1, "sendMsgPacket \"%s\" to host", packet);
        removeChar(logstring, '\n');
        printDateTimeStamp();
        puts(logstring);
        writeToLog(logstring, PROGRAM, "");
    }
    iResult = usingSSL ? SSL_write(mrcHostSsl, packet, (int)strlen(packet)) : send(mrcHostSock, packet, (int)strlen(packet), 0);
    Sleep(10);

    if (iResult == SOCKET_ERROR) {
        _snprintf_s(logstring, sizeof(logstring), -1, "sendMsgPacket failed with error: %d", usingSSL ? SSL_get_error(mrcHostSsl, iResult) : WSAGetLastError());
        printDateTimeStamp();
        puts(logstring);
        writeToLog(logstring, PROGRAM, "");
        return false;
    }
    else {
        for (int i = 0; i < MAX_LATENCIES; i++) {
            if (lt[i].packetSum == -1 && lt[i].packetLen == -1) {
                lt[i].packetSum = packetSum(packet);
                lt[i].packetLen = (int)strlen(packet);
                lt[i].timeSent = currentTimeMillis(); 
                lt[i].isStats = false;
                break;
            }
        }
        return true;
    }
}

/**
 * Sends a packet to the MRC host from local clients.
 */
bool sendHostPacket(char* packet) {
    int iResult;
    char logstring[512] = "";
    if (gVerboseLogging) {
        _snprintf_s(logstring, sizeof(logstring), -1, "sendHostPacket \"%s\" to host", packet);
        removeChar(logstring, '\n');
        printDateTimeStamp();
        if (strstr(packet, "~SERVER~~~IDENTIFY ") != 0 ||  // Don't log Trust commands
            strstr(packet, "~SERVER~~~ROOMPASS ") != 0 ||
            strstr(packet, "~SERVER~~~UPDATE ") != 0 ||
            strstr(packet, "~SERVER~~~ROOMCONFIG ") != 0 ||
            strstr(packet, "~SERVER~~~REGISTER ") != 0) {
            puts("*** [ MRC Trust command packet hidden ] ***");
            writeToLog("*** [ MRC Trust command packet hidden ] ***", PROGRAM, "");
        }
        else {
            puts(logstring);
            writeToLog(logstring, PROGRAM, "");
        }

    }
    iResult = usingSSL ? SSL_write(mrcHostSsl, packet, (int)strlen(packet)) : send(mrcHostSock, packet, (int)strlen(packet), 0);
    Sleep(10);

    if (iResult == SOCKET_ERROR) {
        _snprintf_s(logstring, sizeof(logstring), -1, "sendHostPacket failed with error: %d", usingSSL ? SSL_get_error(mrcHostSsl, iResult) : WSAGetLastError());
        printDateTimeStamp();
        puts(logstring);
        writeToLog(logstring, PROGRAM, "");
        return false;
    }
    else {
        if (strstr(packet, "~NOTME~") == NULL) {
            for (int i = 0; i < MAX_LATENCIES; i++) {
                if (lt[i].packetSum == -1 && lt[i].packetLen == -1) {
                    lt[i].packetSum = packetSum(packet);
                    lt[i].packetLen = (int)strlen(packet);
                    lt[i].timeSent = currentTimeMillis();
                    lt[i].isStats = false;
                    break;
                }
            }
        }
        return true;
    }
}

/**
 * Sends a packet to a specified local client SOCKET.
 */
bool sendClientPacket(SOCKET* sock, char* packet) {    
    int iResult;
    char logstring[512] = "";
    if (gVerboseLogging) {
        _snprintf_s(logstring, sizeof(logstring), -1, "sendClientPacket \"%s\" to socket %d", packet, (int)*sock);
        removeChar(logstring, '\n');
        printDateTimeStamp();
        puts(logstring);
        writeToLog(logstring, PROGRAM, "");
    }
    iResult = send(*sock, packet, (int)strlen(packet), 0);
    Sleep(5);
    if (iResult == SOCKET_ERROR) {
        _snprintf_s(logstring, sizeof(logstring), -1, "sendClientPacket to client #%d failed with error: %d", (int)*sock, WSAGetLastError());
        printDateTimeStamp();
        puts(logstring);
        writeToLog(logstring, PROGRAM, "");
        return false;
    }
    else {     
        return true;
    }
}

/**
 * Sends a packet string to all connected local client sockets.
 */
void sendToLocalClients(char* packet, char* toUser, char* fromUser) {
    for (int c = 0; c < MAX_CLIENTS; c++) {
        if (clients[c].sock != INVALID_SOCKET &&          // Active socket
            (_stricmp(toUser, clients[c].chatter) == 0 || // DirectMSG
             _stricmp(toUser, "CLIENT") == 0 ||           // SERVER messages for any client
             (_stricmp(toUser, "NOTME") == 0 &&           // Include all NOTME messages
              _stricmp(fromUser, clients[c].chatter) != 0) || // not from this user
             _stricmp(toUser, "ALL") == 0 ||              // Some clients still send "ALL"
             strlen(toUser) == 0)) {                      // Messages from anyone to anyone
            sendClientPacket(&clients[c].sock, packet);
        }
    }
}

#if defined(WIN32) || defined(_MSC_VER)    
DWORD WINAPI clientProcess(LPVOID lpArg) {
#else
void* clientProcess(void* lpArg) {
#endif    
    bool cleanLogoff = false;
    SOCKET pSock;
    int pSlot;
    int iResult = 0;
    char thisUser[30] = "";
    char logstring[100] = "";
#if defined(WIN32) || defined(_MSC_VER)    
    struct pClientProc p;
    p = *(struct pClientProc*)lpArg;
    pSock = p.pSock;
    pSlot = p.pClientSlot;
#else   
    struct pClientProc *p = lpArg;
    pSock = p->pSock;
    pSlot = p->pClientSlot;
#endif

    // This process thread is for receiving data from the client on this socket.
    do {
        char clientPacket[PACKET_LEN] = "";
        // Reserve the last byte for a guaranteed NUL terminator -- recv() does
        // not NUL-terminate, and reading a full PACKET_LEN bytes left no room
        // for one, so a full-size read caused every downstream strstr()/
        // strlen() call to read past the end of this buffer.
        iResult = recv(pSock, clientPacket, PACKET_LEN - 1, 0);
        if (iResult > 0) {
            clientPacket[iResult] = '\0';

            if (strlen(thisUser) == 0) {
                char** field;
                int fieldCount = split(clientPacket, '~', &field);
                if (fieldCount >= 7) {
                    strcpy_s(thisUser, sizeof(thisUser), field[0]);
					strcpy_s(clients[pSlot].chatter, sizeof(clients[pSlot].chatter), thisUser);
                    printDateTimeStamp();
                    _snprintf_s(logstring, sizeof(logstring), -1, "%s entered chat (slot #%d occupied).", thisUser, pSlot);
                    puts(logstring);
                    if (gVerboseLogging) {
                        writeToLog(logstring, PROGRAM, "");
                    }
                    char ltccmd[20] = "";
                    _snprintf_s(ltccmd, sizeof(ltccmd), -1, "LATENCY:%lld", gLatency);
                    char* tmppkt = createPacket("SERVER", "", "", "CLIENT", "", "", ltccmd);
                    sendClientPacket(&pSock, tmppkt);
                    free(tmppkt);
                }
                freeSplitResult(field, fieldCount);
            }                    
            if (strstr(clientPacket, "~SERVER~~~LOGOFF~") != 0) {
                cleanLogoff = true;
            }
            if (strstr(clientPacket, "~SERVER~~~NICKCHANGED:") != 0) {
                // The client on this socket received a USERNICK packet, 
                // which changed the chatter name, and it's informing the 
                // bridge here that the name change occurred, so the bridge 
                // needs to update so routing can continue.
                char** field;
                int fieldCount = split(clientPacket, '~', &field);
                int cmdsep = indexOfChar(field[6], ':');
                int argpos = cmdsep + 1;
                strcpy_s(thisUser, sizeof(thisUser), field[6] + argpos);
                strcpy_s(clients[pSlot].chatter, sizeof(clients[pSlot].chatter), thisUser);
                _snprintf_s(logstring, sizeof(logstring), -1, "chatter name on slot #%d updated to %s.", pSlot, thisUser);
                puts(logstring);
                if (gVerboseLogging) {
                    writeToLog(logstring, PROGRAM, "");
                }
                freeSplitResult(field, fieldCount);

                // Since NICKCHANGED is an internal packet from the client
                // to the bridge, don't send it up to the host.
                continue;
            }
            sendHostPacket(clientPacket);
        }
    } while (iResult > 0);

    // inform the server that the user was disconnected.
    if (strlen(thisUser) > 0 && !cleanLogoff) {
        char disconnMsg[MSG_LEN] = "";
        _snprintf_s(disconnMsg, MSG_LEN, -1, "|08- %s was disconnected.", thisUser);
        sendMsgPacket(thisUser, gFromSite, "", "NOTME", "", "", disconnMsg);
    }
    clients[pSlot].sock = INVALID_SOCKET;
    strcpy_s(clients[pSlot].chatter, sizeof(clients[pSlot].chatter), "");
    printDateTimeStamp();
    _snprintf_s(logstring, sizeof(logstring), -1, "%s has left chat (slot #%d cleared).", thisUser, pSlot);
    puts(logstring);
    if (gVerboseLogging) {
        writeToLog(logstring, PROGRAM, "");
    }
    free(lpArg);
    return 0;
}

#if defined(WIN32) || defined(_MSC_VER)    
DWORD WINAPI waitProcess(LPVOID lpArg) {
    WSADATA wsaData;
#else
void* waitProcess(void* lpArg) {
#endif
    SOCKET listenSock = INVALID_SOCKET;
    struct addrinfo* liResult = NULL, * ptrLi = NULL, listener;
    char outboundPacket[PACKET_LEN] = "";
    int iResult; 
#if defined(WIN32) || defined(_MSC_VER)  
    HANDLE hClient[MAX_CLIENTS];  
#else
    pthread_t hClient[MAX_CLIENTS];  
#endif
    DWORD clientThreadId[MAX_CLIENTS];
    while (gConnectionIsDown) { // Waits for a successful connection before proceeding.    
        Sleep(100);
    }

#if defined(WIN32) || defined(_MSC_VER)    
    iResult = WSAStartup(MAKEWORD(2, 2), &wsaData);
    if (iResult != 0) {
        printDateTimeStamp();
        printf("WSAStartup failed with error: %d\r\n", iResult);
        return 1;
    }
	
    ZeroMemory(&listener, sizeof(listener));
#else
    memset(&listener, 0, sizeof listener);
#endif
    listener.ai_family = AF_UNSPEC;
    listener.ai_socktype = SOCK_STREAM;
    listener.ai_protocol = IPPROTO_TCP;
    listener.ai_flags = AI_PASSIVE;    
    iResult = getaddrinfo("localhost", cfg.port, &listener, &liResult);
    if (iResult != 0) {
        printf("getaddrinfo (clients) failed with error: %d\n", iResult);
#if defined(WIN32) || defined(_MSC_VER)  
        WSACleanup();
        return 1;
#else
		return (void*)1;
#endif
    }

    listenSock = socket(liResult->ai_family, liResult->ai_socktype, liResult->ai_protocol);
    if (listenSock == INVALID_SOCKET) {
        printf("client socket failed with error: %d\n", WSAGetLastError());
        freeaddrinfo(liResult);
#if defined(WIN32) || defined(_MSC_VER)  
        WSACleanup();
        return 1;
#else
		return (void*)1;
#endif
    }

    iResult = bind(listenSock, liResult->ai_addr, (int)liResult->ai_addrlen);
    if (iResult == SOCKET_ERROR) {
        char logstring[50] = "";
        _snprintf_s(logstring, sizeof(logstring), -1, "client bind failed with error: %d", WSAGetLastError());
        puts(logstring);
        writeToLog(logstring, PROGRAM, "");
        freeaddrinfo(liResult);
#if defined(WIN32) || defined(_MSC_VER)    
        closesocket(listenSock);
        WSACleanup();
        return 1;
#else
        close(listenSock);
		return (void*)1;
#endif        
    }
    freeaddrinfo(liResult);

    printDateTimeStamp();
    puts("Ready for clients.");
    printDateTimeStamp();
    puts("To exit any time, press CTRL+C.");
    while (listen(listenSock, SOMAXCONN) != SOCKET_ERROR) {
        // Accept a client socket, and run it in its own thread
        SOCKET newSock = INVALID_SOCKET;
        newSock = accept(listenSock, NULL, NULL);
        if ((newSock != INVALID_SOCKET) && newSock != SOCKET_ERROR) {
            bool placed = false;
            for (int i = 0; i < MAX_CLIENTS; i++) {
                if (clients[i].sock == INVALID_SOCKET) {
                    clients[i].sock = newSock;
                    struct pClientProc* pC;
#if defined(WIN32) || defined(_MSC_VER)
                    pC = (struct pClientProc*)malloc(sizeof(struct pClientProc));
#else
                    pC = malloc(sizeof * pC);
#endif
                    if (pC == NULL) {
                        // allocation failed -- release the slot we just claimed
                        // and treat this exactly like "no slot available"
                        clients[i].sock = INVALID_SOCKET;
                        break;
                    }
                    pC->pClientSlot = i;
                    pC->pSock = newSock;
#if defined(WIN32) || defined(_MSC_VER)
                    hClient[i] = CreateThread(NULL, 0, clientProcess, pC, 0, &clientThreadId[i]);
#else
                    pthread_create(&hClient[i], NULL, clientProcess, (void*)pC);
#endif
                    placed = true;
                    break;
                }
            }
            if (!placed) {
#if defined(WIN32) || defined(_MSC_VER)
                closesocket(newSock);
#else
                close(newSock);
#endif
                printDateTimeStamp();
                puts("Client rejected: MAX_CLIENTS limit reached.");
                writeToLog("Client rejected: MAX_CLIENTS limit reached.", PROGRAM, "");
            }
        }
    }
#if defined(WIN32) || defined(_MSC_VER)  
    return 0;
#else
	return (void*)0;
#endif   
}

#if defined(WIN32) || defined(_MSC_VER)
#include <wincrypt.h>
void load_windows_system_certs(SSL_CTX* ssl_ctx) {
    HCERTSTORE hStore = CertOpenSystemStoreA((HCRYPTPROV)NULL, "ROOT");
    if (!hStore) {
        printDateTimeStamp();
        puts("Warning: CertOpenSystemStoreA failed.");
        return;
    }

    X509_STORE* ossl_store = SSL_CTX_get_cert_store(ssl_ctx);
    PCCERT_CONTEXT pContext = NULL;

    while ((pContext = CertEnumCertificatesInStore(hStore, pContext)) != NULL) {
        const unsigned char* cert_bytes = pContext->pbCertEncoded;
        X509* x509 = d2i_X509(NULL, &cert_bytes, pContext->cbCertEncoded);
        if (x509) {
            X509_STORE_add_cert(ossl_store, x509);
            X509_free(x509);
        }
    }
    CertCloseStore(hStore, 0);
}
#endif

SSL* performSslHandshake(SOCKET* sock) {
    ctx = SSL_CTX_new(TLS_client_method());
    if (!ctx) {
        printDateTimeStamp();
        puts("!ctx...");
        writeToLog("!ctx...", PROGRAM, "");
        return NULL;
    }

    if (!skipSSLcertCheck) {
        // 1. Configure OpenSSL to require strict peer validation
        SSL_CTX_set_verify(ctx, SSL_VERIFY_PEER, NULL);
#if defined(WIN32) || defined(_MSC_VER)
        // Dynamically pull certificates directly out of the active Windows OS store
        load_windows_system_certs(ctx);
#else
        // Fall back to standard Linux directory pathways if compiled for Linux
        if (SSL_CTX_set_default_verify_paths(ctx) != 1) {
            printDateTimeStamp();
            puts("Warning: Failed to load default verify paths.");
        }
#endif
    }

    SSL* ssl = SSL_new(ctx);
    if (!ssl) {
        printDateTimeStamp();
        puts("!ssl...");
        writeToLog("!ssl...", PROGRAM, "");
        SSL_CTX_free(ctx);
        ctx = NULL;
        return NULL;
    }

    if (!skipSSLcertCheck) {
        // 3. Enable automatic hostname verification against the configured host string
        // This blocks an attacker who presents a valid certificate for a completely different website.
        X509_VERIFY_PARAM* param = SSL_get0_param(ssl);
        X509_VERIFY_PARAM_set_hostflags(param, X509_CHECK_FLAG_NO_PARTIAL_WILDCARDS);
        if (X509_VERIFY_PARAM_set1_host(param, cfg.host, 0) != 1) {
            printDateTimeStamp();
            puts("Failed to set verification hostname.");
            SSL_free(ssl);
            SSL_CTX_free(ctx);
            ctx = NULL;
            return NULL;
        }
    }

    if (SSL_set_fd(ssl, (int)*sock) != 1) {
        SSL_free(ssl);
        SSL_CTX_free(ctx);
        printDateTimeStamp();
        puts("SSL_set_fd failed.");
        writeToLog("SSL_set_fd failed", PROGRAM, "");
        ctx = NULL;
        return NULL;
    }

    if (SSL_connect(ssl) <= 0) {
        //ERR_print_errors_fp(stderr); // don't need for deployment
        printDateTimeStamp();
        puts("SSL_connect failed (Verification or handshake failure).");
        writeToLog("SSL_connect failed", PROGRAM, "");
        SSL_free(ssl);
        SSL_CTX_free(ctx);
        ctx = NULL;
        return NULL;
    }
    return ssl;
}


void processPacket(char* packet) {
    char* fromUser = "", * fromSite = "", * fromRoom = "", * toUser = "", * msgExt = "", * toRoom = "", * body = "";
    char** field;
    int fieldCount = split(packet, '~', &field);
    if (fieldCount >= 7) {
        fromUser = _strdup(field[0]);
        fromSite = _strdup(field[1]);
        fromRoom = _strdup(field[2]);
        toUser = _strdup(field[3]);
        msgExt = _strdup(field[4]);
        toRoom = _strdup(field[5]);
        body = _strdup(field[6]);
        for (int iml = 0; iml < MAX_LATENCIES; iml++) {
            if (lt[iml].packetSum == -1 && lt[iml].packetLen == -1) {
                break;
            }

            if ((lt[iml].packetSum == packetSum(packet) && lt[iml].packetLen == (int)strlen(packet)) || (lt[iml].isStats == true && strstr(body, "STATS") != 0)) {
                gLatency = currentTimeMillis() - lt[iml].timeSent;
                initializeLt();
                char ltccmd[20] = "";
                _snprintf_s(ltccmd, sizeof(ltccmd), -1, "LATENCY:%lld", gLatency);
                char* tmppkt = createPacket("SERVER", "", "", "CLIENT", "", "", ltccmd);
                sendToLocalClients(tmppkt, "", "SERVER");
                free(tmppkt);
                if (gVerboseLogging) {
                    printDateTimeStamp();
                    puts(ltccmd);
                    writeToLog(ltccmd, PROGRAM, "");
                }
                break;
            }
        }

        if (strcmp(fromUser, "SERVER") == 0) {
            for (int ii = 0; packet[ii] != '\0'; ii++) { // replace control characters with underscores
                if (packet[ii] > 6 && packet[ii] < 32 && packet[ii] != 10) { // all except for "card" characters and LF
                    if (gVerboseLogging) {
                        printDateTimeStamp();
                        printf("replacing ascii %d (%c).\r\n", packet[ii], packet[ii]);
                    }
                    packet[ii] = '_';
                }
            }

            // Server acknowledged our connection, so send the INFO packets.
            if (strcmp(body, "HELLO") == 0) {
                sendCmdPacket("", "", "INFOWEB:%s", cfg.web);
                sendCmdPacket("", "", "INFOTEL:%s", cfg.tel);
                sendCmdPacket("", "", "INFOSSH:%s", cfg.ssh);
                sendCmdPacket("", "", "INFOSYS:%s", cfg.sys);
                sendCmdPacket("", "", "INFODSC:%s", cfg.dsc);
                sendCmdPacket(gProcessID, "", "IMALIVE:%s", cfg.name);
                char capStr[100] = "";
                _snprintf_s(capStr, sizeof(capStr), -1, "%s%s%s", "MCI", (cfg.ssl ? " SSL" : ""), " CTCP GOODBYE USERROOM");
                sendCmdPacket(gHash, "", "CAPABILITIES:%s", capStr);
                Sleep(20);

                // Inform the local clients that the reconnect occurred.
                if (gReconnect) {
                    char* tmppkt = createPacket("SERVER", "", "", "CLIENT", "", "", "RECONNECT");
                    sendToLocalClients(tmppkt, "", "SERVER");
                    free(tmppkt);
                    gReconnect = false;
                }
            }
            // Server is checking whether we're still up, so let it know.
            else if (_stricmp(body, "ping") == 0) {
                char epochTime[20] = "";
                _snprintf_s(epochTime, sizeof(epochTime), -1, "%lld", currentTimeMillis());
                sendCmdPacket(gProcessID, epochTime, "IMALIVE:%s", cfg.name);
                sendCmdPacket("", "", "STATS", ""); // As long as we're letting the server know IMALIVE, might as well request stats.
            }
            else if (strncmp(body, "STATS:", 6) == 0) {
                char stats[30] = "";
                strcpy_s(stats, sizeof(stats), body + 6);
                FILE* mrcstats;
#if defined(WIN32) || defined(_MSC_VER)
                fopen_s(&mrcstats, MRC_STATS_FILE, "w+");
#else
                mrcstats = fopen(MRC_STATS_FILE, "w+");
#endif
                if (mrcstats != NULL) {
                    fprintf(mrcstats, "%s", stats);
                    fclose(mrcstats);
                }
                sendToLocalClients(packet, toUser, fromUser);
            }
            else if (strcmp(body, "GOODBYE") == 0) {
                // GOODBYE : Server is gracefully closing connection. [NEW in 1.4]
                // Sent only if client reports the CAPABILITY
                gConnectionIsDown = true;
                printDateTimeStamp();
                puts("Server is closing the connection.");
                writeToLog("Server is closing the connection.", PROGRAM, "");
            }
            else {
                // these are SERVER messages FROM MRC; should go to all applicable active local clients
                sendToLocalClients(packet, toUser, fromUser);
            }
        }
        else {
            // these are CHAT messages FROM MRC USERS; should go to all applicable active local clients
            sendToLocalClients(packet, toUser, fromUser);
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

void mrcHostProcess() {
#if defined(WIN32) || defined(_MSC_VER)    
    WSADATA wsaData;
#endif    
    struct addrinfo* mhResult = NULL, * ptrMh = NULL, mrcHost;
    int iResult;
    char logstring[512] = "";
    char handshake[256] = "";
    _snprintf_s(handshake, 256, -1, "%s~%s/%s.%s/%s.%s", cfg.name, cfg.soft, PLATFORM, ARC, PROTOCOL_VERSION, UMRC_VERSION);
    printDateTimeStamp();
    puts("Starting up...");
    usingSSL = false;
    mrcHostSsl = NULL;
    ctx = NULL;

#if defined(WIN32) || defined(_MSC_VER)    
    iResult = WSAStartup(MAKEWORD(2, 2), &wsaData);
    if (iResult != 0) {
        printDateTimeStamp();
        _snprintf_s(logstring, sizeof(logstring), -1, "WSAStartup failed with error: %d", iResult);
        puts(logstring);
        writeToLog(logstring, PROGRAM, "");
        return;
    }	
    ZeroMemory(&mrcHost, sizeof(mrcHost));
#else
    memset(&mrcHost, 0, sizeof mrcHost);
#endif
    mrcHost.ai_family = AF_UNSPEC;
    mrcHost.ai_socktype = SOCK_STREAM;
    mrcHost.ai_protocol = IPPROTO_TCP;
    printDateTimeStamp();
    printf("Connecting to %s:%s...", cfg.host, cfg.port);
    iResult = getaddrinfo(cfg.host, cfg.port, &mrcHost, &mhResult);
    if (iResult != 0) {
        _snprintf_s(logstring, sizeof(logstring), -1, "getaddrinfo failed with error: %d", iResult);
        puts(logstring);
        writeToLog(logstring, PROGRAM, "");
#if defined(WIN32) || defined(_MSC_VER)
        WSACleanup();
#endif
        return;
    }

    // Attempt to connect to an address until one succeeds
    for (ptrMh = mhResult; ptrMh != NULL; ptrMh = ptrMh->ai_next) {
        mrcHostSock = socket(ptrMh->ai_family, ptrMh->ai_socktype, ptrMh->ai_protocol);
        if (mrcHostSock == INVALID_SOCKET) {            
            _snprintf_s(logstring, sizeof(logstring), -1, "socket failed with error: %d", WSAGetLastError());
            puts(logstring);
            writeToLog(logstring, PROGRAM, "");
#if defined(WIN32) || defined(_MSC_VER)    
            WSACleanup();
#endif            
            return;
        }

        iResult = connect(mrcHostSock, ptrMh->ai_addr, (int)ptrMh->ai_addrlen);
        if (iResult == SOCKET_ERROR) {            
            closesocket(mrcHostSock);
            _snprintf_s(logstring, sizeof(logstring), -1, "connect failed with error: %d. ", WSAGetLastError());
            puts(logstring);
            writeToLog(logstring, PROGRAM, "");
            mrcHostSock = INVALID_SOCKET;
            continue;
        } else {
            printPipeCodeString(OK);
        }

        if (cfg.ssl) {
            if (skipSSLcertCheck) {
                printDateTimeStamp();
                printPipeCodeString("|12Skipping SSL cert check|07\r\n");
            }
            printDateTimeStamp();
            printf("SSL...");
            SSL_library_init();
            OpenSSL_add_all_algorithms();
            SSL_load_error_strings();
            mrcHostSsl = performSslHandshake(&mrcHostSock);
            if (mrcHostSsl != NULL) {
                usingSSL = true;
                printPipeCodeString(OK);
                if (gVerboseLogging) {
                    writeToLog("SSL...OK", PROGRAM, "");
                }
            }
            else {
                closesocket(mrcHostSock);
                mrcHostSock = INVALID_SOCKET;
                puts("failed.");   
            }
        }
        break;
    }
    freeaddrinfo(mhResult);

    if (mrcHostSock == INVALID_SOCKET) {
        puts("Unable to connect to server!");
        writeToLog("Unable to connect to server!", PROGRAM, "");
#if defined(WIN32) || defined(_MSC_VER)
        WSACleanup();
#endif
        return;
    }
    printDateTimeStamp();
    printf("Sending handshake:\"%s\" ... ", handshake);    
    iResult = usingSSL ? SSL_write(mrcHostSsl, handshake, (int)strlen(handshake)) : send(mrcHostSock, handshake, (int)strlen(handshake), 0);
    if (iResult == SOCKET_ERROR) {
        closesocket(mrcHostSock);
        _snprintf_s(logstring, sizeof(logstring), -1, "send failed with error: %d\r\n", usingSSL ? SSL_get_error(mrcHostSsl, iResult) : WSAGetLastError());
        puts(logstring);
        writeToLog(logstring, PROGRAM, "");
#if defined(WIN32) || defined(_MSC_VER)    
        WSACleanup();
#endif        
        return;
    }
    else {
        printPipeCodeString(OK);
        gConnectionIsDown = false;
        gHasConnected = true;
        if (gRetry > 0) {
            writeToLog("Reconnection successful", PROGRAM, "");
        }
        gRetry = 0;
    }   

    char partialPacket[512] = "";

    // Main loop...
    //
    do {             
        Sleep(1);
        iResult = 0;
        char inboundData[DATA_LEN] = "";
        size_t bytesread = 0;              
        if (gConnectionIsDown) {
            break;
        }

        // If a partial packet was captured in the last loop, place it in 
        // front of the next inbound data we read from the host.
        // 
        if (strlen(partialPacket) > 0)
        {
            strcpy_s(inboundData, DATA_LEN, partialPacket);
            bytesread = strlen(partialPacket);
            if (gVerboseLogging) {
                printDateTimeStamp();
                printf("partial packet recovered: %s\r\n", partialPacket);
                writeToLog("partial packet recovered:", PROGRAM, "");
                writeToLog(partialPacket, PROGRAM, "");
            }
            strcpy_s(partialPacket, sizeof(partialPacket), "");
        }
		
        // IMPORTANT: leave room for the bytes already copied into inboundData
        // (bytesread) plus a trailing NUL. Previously this always requested
        // DATA_LEN bytes regardless of bytesread, which could write past the
        // end of inboundData whenever a partial packet was carried over from
        // the previous loop iteration -- a remotely-triggerable stack buffer
        // overflow driven by data from the MRC host connection.
        size_t maxRead = (bytesread < DATA_LEN - 1) ? (DATA_LEN - 1 - bytesread) : 0;
        iResult = usingSSL ? SSL_read(mrcHostSsl, inboundData + bytesread, (int)maxRead) : recv(mrcHostSock, inboundData + bytesread, (int)maxRead, 0);
        if (iResult > 0) {
            inboundData[bytesread + iResult] = '\0'; // guarantee NUL-termination before treating this as a C string
        }
        
        if (iResult > 0) {

            char** packets;
            int pktCount = split(inboundData, '\n', &packets); // inboundData often contains multiple packets
            
            for (int i = 0; i < pktCount; i++) {

                char packet[PACKET_LEN] = "";
                _snprintf_s(packet, PACKET_LEN, -1, "%s\n", packets[i]);

                // the last packet in the array should typically be empty (just a LF).. 
                // if it's not, then consider it a partial packet that needs to be 
                // prefixed to the next inboundData read
                if (pktCount > 1 && i == pktCount - 1 && strcmp("\n", packet) != 0) {
                    if (gVerboseLogging) {
                        printDateTimeStamp();
                        printf("partial packet detected: \"%s\"\r\n", packet);
                        writeToLog("partial packet detected:", PROGRAM, "");
                        writeToLog(packet, PROGRAM, "");
                    }
                    strcpy_s(partialPacket, sizeof(partialPacket), packet); 
                    removeChar(partialPacket, '\n'); // strip out the LF
                    break;
                }

                if (strstr(packet, "~") == NULL) { // Anything that doesn't contain a tilde 
                    continue;                      // isn't a valid packet, so skip it.
                }

                if (gVerboseLogging) {
                    _snprintf_s(logstring, sizeof(logstring), -1, "received \"%s\" from host", packet);
                    removeChar(logstring, '\n'); // strip out the LF
                    printDateTimeStamp();
                    puts(logstring);
                    writeToLog(logstring, PROGRAM, "");
                }  

                if (countOfChars(packet, '~') < 6) { // invalid packets have fewer than 6 tildes
                    if (gVerboseLogging) {
                        printDateTimeStamp();
                        printf("WARNING: invalid packet: \"%s\"\r\n", packet);
                    }
                    writeToLog("WARNING: invalid packet:", PROGRAM, "");
                    writeToLog(packet, PROGRAM, "");
                    continue;
                }  

                processPacket(packet);
            }

            freeSplitResult(packets, pktCount);
        }
        else if (iResult == 0) {
            int errcode = usingSSL ? SSL_get_error(mrcHostSsl, iResult) : WSAGetLastError();            
            printDateTimeStamp();
            _snprintf_s(logstring, sizeof(logstring), -1, "Connection closed with error: %d", errcode);
            puts(logstring);
            writeToLog(logstring, PROGRAM, "");
			if (usingSSL) {
				unsigned long err_code = ERR_get_error();
                ERR_error_string_n(err_code, logstring, sizeof(logstring));
                printDateTimeStamp();
                puts(logstring);
                writeToLog(logstring, PROGRAM, "");
				ERR_clear_error();
			}
        }
        else {
            int errcode = usingSSL ? SSL_get_error(mrcHostSsl, iResult) : WSAGetLastError();            
            printDateTimeStamp();
            _snprintf_s(logstring, sizeof(logstring), -1, "recv failed with error: %d", errcode);
            puts(logstring);
            writeToLog(logstring, PROGRAM, "");
			if (usingSSL) {
				unsigned long err_code = ERR_get_error();
                ERR_error_string_n(err_code, logstring, sizeof(logstring));
				printDateTimeStamp();
				puts(logstring);
                writeToLog(logstring, PROGRAM, "");
				ERR_clear_error();
			}
        }
    } while (iResult > 0 && !gConnectionIsDown);

    if (!gConnectionIsDown) { // Consider it a "reconnect" if the connection was up
        gReconnect = true;
    }    

    gConnectionIsDown = true;

    // cleanup
    shutdown(mrcHostSock, SD_SEND);
    closesocket(mrcHostSock);
#if defined(WIN32) || defined(_MSC_VER)
    WSACleanup();
#endif
    if (usingSSL) {
        if (mrcHostSsl != NULL) {
            SSL_shutdown(mrcHostSsl);
            SSL_free(mrcHostSsl);
            mrcHostSsl = NULL;
        }
        if (ctx != NULL) {
            SSL_CTX_free(ctx);
            ctx = NULL;
        }
        usingSSL = false;
    }
}

int main(int argc, char** argv)
{
    int maxRetries = DEFAULT_MAX_RETRIES;
    int retryWaitSeconds = DEFAULT_RETRY_WAIT_SECONDS;
    char* clientport;
#if defined(WIN32) || defined(_MSC_VER)
    HANDLE hClient;
    DWORD clientThreadId;
    hCon = GetStdHandle(STD_OUTPUT_HANDLE);
    if (hCon == INVALID_HANDLE_VALUE) return 1;
    _snprintf_s(gProcessID, sizeof(gProcessID), -1, "%d", GetCurrentProcessId());
    calculate_sha256_of_file("umrc-bridge.exe", gHash, sizeof(gHash));
#else 
    pthread_t hClient;
    _snprintf_s(gProcessID, sizeof(gProcessID), -1, "%d", getpid());
    calculate_sha256_of_file("umrc-bridge", gHash, sizeof(gHash));
#endif

    for (int i = 0; i < MAX_CLIENTS; i++) {
        clients[i].sock = INVALID_SOCKET;
        strcpy_s(clients[i].chatter, sizeof(clients[i].chatter), "");
    }
	
    initializeLt();

    // logo time...
    puts("\r\n\r\n|~|\\                           /|\\                           /|~|");
    puts("| |  |\\                     /|  |  |\\                     /|  | |");
    puts("| |  |  |\\               /|  |  |  |  |\\               /|  |  | |");
    puts("| |  |  |  |\\         /|  |  |  |  |  |  |\\         /|  |  |  | |");
    puts("| |  |  |  |  |\\   /|  |  |  |  |  |  |  |  |\\   /|  |  |  |  | |");
    puts("| |  |  |  |  |  |  |  |  |  |  |  |  |  |  |  |  |  |  |  |  | |");
    puts("+-+------------===================================------------+-+");
    printf("|              <    u M R C - B R I D G E v%s   >              |\r\n", UMRC_VERSION);
    puts("+-+------------===================================------------+-+");

    for (int i = 0; i < argc; i++) {
        if (_strnicmp(argv[i], "-?", 2) == 0) {
            puts("\r\nuMRC-Bridge options:\r\n");
            puts("-V     Enable verbose logging. Display and log all packet strings.");
            puts("-R[n]  Maximum connection retry attempts. Default=Infinite.");
            puts("-W[n]  Number of seconds before retrying. Default=5.");
            puts("-S     Skip SSL cert check.");
            return 0;
        }
        else if (_stricmp(argv[i], "-V") == 0) {
            gVerboseLogging = true;
            printDateTimeStamp();
            printf("Verbose logging ");
            printPipeCodeString(OK);
        }
        else if(_strnicmp(argv[i], "-R", 2) == 0) {
            maxRetries = atoi(argv[i] + 2);
        }
        else if (_strnicmp(argv[i], "-W", 2) == 0) {
            retryWaitSeconds = atoi(argv[i] + 2);
            if (retryWaitSeconds <= 0) {
                retryWaitSeconds = DEFAULT_RETRY_WAIT_SECONDS;
            }
            printDateTimeStamp();
            printf("Retry wait seconds: %d\r\n", retryWaitSeconds);
        }
        else if (_strnicmp(argv[i], "-S", 2) == 0) {
            skipSSLcertCheck = true;
        }
    }
    
    if (loadData(&cfg, CONFIG_FILE) != 0) {
        printDateTimeStamp();
        puts("Invalid config. Run setup.");
        if (gVerboseLogging) {
            writeToLog("Invalid config. Run setup.", PROGRAM, "");
        }
        return -1;
    }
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

    // create a new thread for waiting for client connections.
    clientport = cfg.port;
#if defined(WIN32) || defined(_MSC_VER)
    hClient = CreateThread(NULL, 0, waitProcess, NULL, 0, &clientThreadId);
#else
    pthread_create(&hClient, NULL, waitProcess, NULL);
#endif

    printDateTimeStamp();
    if (maxRetries == 0) {
        puts("Max connection retries: Infinite");
    }
    else {
        printf("Max connection retries: %d\r\n", maxRetries);
    }
    
    // If we've connected successfully at least once, then the "maxRetries" takes effect,
    // otherwise give up after 10 attempts.
    while (gHasConnected ? (maxRetries > 0 ? (gRetry < maxRetries) : true) : (gRetry <10)) {
        mrcHostProcess();    
        Sleep(retryWaitSeconds * 1000);
        gRetry = gRetry + 1;
        printDateTimeStamp();
        char logstring[50] = "";
		if (maxRetries == 0 && gHasConnected) {
		   _snprintf_s(logstring, sizeof(logstring), -1, "Retry %d...\r\n", gRetry);
		} else {
		   _snprintf_s(logstring, sizeof(logstring), -1, "Retry %d of %d...\r\n", gRetry, gHasConnected ? maxRetries : 10);
		}
        puts(logstring);
        writeToLog(logstring, PROGRAM, "");        
    }

    return 0;
}

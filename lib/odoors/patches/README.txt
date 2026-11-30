OpenDoors: immediate Enter on DOOR32 sockets
==========================================

Reported setup: uMRC v108, Linux, Synchronet BBS, DOOR32.SYS, SSH.
A bare carriage return is held by OpenDoors' Telnet parser until another
byte arrives. That makes Enter appear to need a second press. Return CR
immediately and remember to discard an optional following LF or NUL.

immediate-enter.patch contains the source change and the corresponding
OpenDoors unit-test adjustment. It applies to codefenix-dev/OpenDoors at:

    a02e7e6619c6a575c9957d96a7e2d55f7cb1d2a1

Only ODCom.o in the two Linux archives is replaced. All other archive
members are preserved. OpenDoors' public header at that revision is
identical to umrc-client/OpenDoor.h. No uMRC input polling changes are
needed.

Rebuild (paths below are absolute):

    git clone https://github.com/codefenix-dev/OpenDoors.git /path/to/OpenDoors
    cd /path/to/OpenDoors
    git checkout a02e7e6619c6a575c9957d96a7e2d55f7cb1d2a1
    git apply /path/to/uMRC/lib/odoors/patches/immediate-enter.patch
    mkdir -p build/enter-x64 build/enter-arm64
    cc -O2 -fPIC -Iinclude -Isrc -c src/ODCom.c -o build/enter-x64/ODCom.o
    aarch64-linux-gnu-gcc -O2 -fPIC -Iinclude -Isrc -c src/ODCom.c \
        -o build/enter-arm64/ODCom.o
    ar r /path/to/uMRC/lib/odoors/linux-x64/libODoors.a build/enter-x64/ODCom.o
    ar r /path/to/uMRC/lib/odoors/linux-arm64/libODoors.a build/enter-arm64/ODCom.o

Compilers used: GCC 13.3.0 (x64), aarch64-linux-gnu-gcc 13.3.0 (arm64).
The arm64 object is cross-compiled; runtime testing requires an arm64 host.

Regression check, from the uMRC directory on Linux:

    sh tests/socket-enter.sh

The test uses a local socket pair and OpenDoors' private transport API,
so it exercises the actual bundled archive without requiring a live BBS
or an MRC host. It covers a single CR with no suffix, consecutive CRs,
CR followed by text, combined and fragmented CRLF/CR-NUL, idle reads,
Telnet negotiation, escaped IAC, and standalone LF. Before the fix it
fails with "input was held waiting for another byte".

OpenDoors' own targeted test (requires Clang):

    python3 unit/tools/run.py --function ODComGetByte
    python3 unit/tools/inventory.py --check
    python3 unit/tools/check.py

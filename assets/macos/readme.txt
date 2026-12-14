 uMRC  ┌──── ▄█▀▀▀▀▀█▄ ───┬───┬───┬─┐
 v109┌──── ▄██ ▄███ ▀▀█▄ ·────────┐ ┤
   ┌──── ▄█▀▀ ▐█▀ ▀ █ ██  ▄ ▄ ▄ · │ │
 ┌──── ▄█▀ ▄██▄▀█▄▄██ ██  █████ · │ ┤
┌─── ▄█▀ ▐██▀▀█▌ ▀▀▀ ▄█▀  ▐▄█▄▌   │ │
┌─ ▄█▀ ▄▄ ██▄████  ▄█▀  · ▐█╫█▌ cf│ ┤
 ▄▀▀ ▄█▀██▄▀██▌  ▄█▀  · · · · · · ┘ │
 █ ▐█▀██▄▀██▄▀ ▄█▀    Universal     ┘
▄▀  ██▄▀██ ▀ ▄█▀   Multi-Relay Chat
▀ ▐█▄▀██ ▀ ▄█▀       Client Door
▐█▄▀██▄▀ ▄█▀ .│┌────────────────────┐
 ▀███▀ ▄█▀ .││|│ ■ macOS ARM64      │
█▄ ▀ ▄█▀ .││|│││ ■ Variable themes  │
 ▀█▄█▀ .││|│││││ ■ SSL capable      │
 └ ▀ ──┴─┴─┴─┴─┴────────────────────

by Craig Hendricks
codefenix@conchaos.synchro.net
  https://conchaos.synchro.net/umrc
  https://github.com/codefenix-dev/uMRC


What is uMRC?

uMRC is a full-featured, cross-platform Multi-Relay Chat client for BBSes. It
runs as a native door on your system, letting you access Multi-Relay Chat
without having to install and maintain a Mystic BBS instance with Python. In
other words, as long as your BBS is capable of running DOOR32.SYS doors, then 
you and your users can participate in MRC.

It should be compatible with any DOOR32.SYS capable BBS, however the macOS
build has not actually been tested on a real macOS BBS as of the time of this
writing. I personally use it in local mode on my MacBook Pro M3 all the time
though. The code was compiled for macOS on Apple Silicon, so in theory it 
should work on Hermes BBS, Synchronet, Magicka, or EniGMA 1/2. Those are the
BBS types I'm currently aware of, but maybe there are more. If you decide to 
try it out, please let me know how it works for you so I can update this
documentation.


Features:

- Secure SSL MRC host connections
- Automatic host reconnection & rejoin
- TAB username auto-completion. Repeated TAB presses cycle through matching
  usernames.
- Password masking (e.g.: /identify ********)
- Mention counter
- Built-in chat and mention history scrollback
- Pipe code color support
- CTCP command support
- Various theme options
- Twit filter
- Extended chat input beyond standard 140 characters
- Support for termsizes beyond 80x25 (dropfile dependent)


Files Included:

- setup:            Setup utility
- umrc-bridge:      MRC host connection program (multiplexer)
- umrc-client:      MRC Client door
  [screens]:        Subdirectory containing ANSI & text files
  - intro.ans:      Intro/main menu & status screen
  - help.txt:       Help file showing basic chat commands
  - helpcolors.txt:   Pipe color code usage
  - helpctcp.txt:     Client-to-client protocol usage
  - helpinput.txt:    Basic chat input usage
  - helpmentions.txt: About mentions
  - helpnick.txt:     Display Name/Nick settings menu
  - helpscroll.txt:   About scrollback
  - helpset.txt:      Chatter settings menu
  - helptopics.txt:   List of available topics
  - helptwit.txt:     Twit list management
  [themes]:         Subdirectory containing ANSI files
  - *.ans:          ANSI theme files


Install Instructions:

If you have any existing MRC process currently running, stop it at
this time. The MRC host generally does not play well with concurrent
connections from the same BBS.

1. Extract all files to their own directory, keeping the structure
   the same as shown above in the list of files included.

   Example:  /doors/umrc

   If the pre-built binaries don't run on your system for some reason,
   try compiling from source using the latest code from the GitHub
   project page. Instructions are provided in the build.txt file at:
   https://github.com/codefenix-dev/uMRC


2. Run setup, and press 1 to begin.

   For the first 3 prompts, you can simply press enter to accept the
   default values:

    a. The MRC host address defaults to na-multi.relaychat.net, or you 
       can select one of the other federated servers for your region.
       If in the future the MRC host address changes, it can be entered 
       here.
	   
    b. SSL is recommended for secure connections to the MRC host and
       should be left enabled, but can optionally be disabled if needed.

    c. The MRC host port number defaults to 5001 if using SSL,
       or 5000 if using a standard socket.


   The remaining prompts are about your BBS:

    d. BBS name \*

    e. BBS software (pick from a list or enter an option not listed)

    f. BBS website \* (include either http:// or https://)

    g. BBS telnet address & port \* (you don't need to include telnet://)

    h. BBS SSH address & port \* (you don't need to include ssh://)

    i. Sysop name \* (this is you!)

    j. Short description of your BBS \*

   Pipe color codes are allowed in options marked with an asterisk (\*)

   Supported pipe color codes:

    |01 ... dark blue                       |16 ... black background
    |02 ... dark green                      |17 ... blue background
    |03 ... dark cyan                       |18 ... green background
    |04 ... dark red                        |19 ... cyan background
    |05 ... dark magenta                    |20 ... red background
    |06 ... brown (dark yellow)             |21 ... magenta background
    |07 ... gray                            |22 ... brown background
    |08 ... dark gray (bright black)        |23 ... gray background
    |09 ... bright blue
    |10 ... bright green
    |11 ... bright cyan
    |12 ... bright red
    |13 ... bright magenta
    |14 ... yellow
    |15 ... white

   After you've entered your information, it will be displayed to you,
   with the option to re-enter everything, or quit. Your settings will
   be saved to a file called mrc.cfg.

3. Run umrc-bridge. This program is responsible for maintaining a
   connection to the MRC host and passing chat traffic back and forth
   between the host and your BBS. It must run continuously in order for
   umrc-client to work, so it's recommended to have this program
   launch on system startup.
   
   When SSL is enabled, umrc-bridge will validate the MRC host's SSL cert
   against the host name. If this validation check fails, the connection
   attempt fails. This validation check can be skipped by specifying -S
   on the command line.

   When umrc-bridge starts up, it should say "Ready for clients" if
   successful.

   umrc-bridge takes an optional -V command line switch, which enables
   verbose logging. This logs all packets passed through the bridge to
   umrc.log, which can be useful for troubleshooting purposes.

   After making a successfully connection to the MRC host, umrc-bridge
   makes unlimited automatic reconnect attempts in the event the connection
   is lost. This can be changed by starting umrc-bridge with the -Rx option,
   where "x" is the number of retries (e.g.: -R30 for 30 retries).

   The -W option can be used to specify the wait time between retries
   (e.g.: -W10 for 10 seconds). The default is 5 seconds.

4. Set up a menu item to launch a native door on your BBS.

   DOOR32.SYS is the standard drop file to use in most cases, but other drop
   file formats like DOOR.SYS or CHAIN.TXT may be used and may actually be 
   preferable for reasons explained further below.

   The basic DOOR32.SYS command line syntax is:

     ./umrc-client -D /path/to/DOOR32.SYS

   It has been observed that using the DOOR32.SYS drop file type with this
   door can lead to user-input issues on Mystic under 'Nix. If DOOR32.SYS
   does not work properly with your BBS type, then use DOOR.SYS instead.

   Also refer to your BBS software documentation on whether the ./ prefix
   needs to be included.

   If you get an error saying, "Invalid config. Run setup", it means you either
   did not run Setup, or you're not launching umrc-client from its own
   directory. On some BBSes (like Mystic) it is necessary to use a batch
   file or bash script to launch the door. Something like the below ought
   to do the trick:


     #bash
     # call this file "launch.sh" and pass the node number (%N) to it
     cd /path_to/umrc
     ./umrc-client -D /path_to/temp$1/door.sys


   umrc-client takes an OPTIONAL -IP parameter, so that sysops may include the
   user's IP address. If used, umrc-client reports the user IP to the host,
   which grants the host greater control over banning users without banning an
   entire BBS.

   Usage: -IPxxx.xxx.xxx.xxx (no space between "IP" and the actual IP)

	   On Synchronet, %i specifies the user's IP:

		 ./umrc-client -D /path_to/DOOR32.SYS -IP%i

	   On Mystic, %4 specifies the user's IP:

		 ./umrc-client -D /path_to/DOOR32.SYS -IP%4

   The -IP should only be used if the BBS is capable of knowing a user's IP
   and passing it to the door. Check your BBS documentation.


   To run the client locally from the command line, use the -L option:

     ./umrc-client -L

   NOTE: It will only run as user number 1 (Sysop) in local mode. Minutes
   are unlimited in local mode.
   
   Local terminal dimensions may be specified with the -LCOLS and LROWS 
   parameters:
   
     ./umrc-client -L -LCOLS132 -LROWS37
	 
   That would specify 132 columns and 37 rows. Note there is no space between
   the parameter name and the parameter value.

   When launched from the BBS, umrc-client honors the termsize reported by the 
   drop file. Some drop files, like CHAIN.TXT report both the terminal's 
   available columns and rows to the door, allowing umrc-client to run at any 
   termsize, such as 132x37.
   
   If you're using any drop file type other than DOOR32.SYS, you may also need
   to pass the socket handle using the `-SOCKET` parameter. Check your BBS
   documentation for usage.

   ./umrc-client -D /path_to/CHAIN.TXT -SOCKET <socket_handle>
   
   The standard termsize of 80x23 gets used if no row and/or column size 
   information is given in the drop file, as well as in local mode.
   
   umrc-client can optionally skip the main menu on launch and place the user
   directly into chat with the -SKIPMENU option:
   
   umrc-client -D /path_to/CHAIN.TXT -SILENT -SOCKET <socket_handle> -SKIPMENU
   
   New users will still be prompted to pick their default settings on their
   first run.
   
   Specifying -NOTIMEOUT will prevent the remaining time from dropping below 60
   minutes while in chat, effectively disabling timeouts. Otherwise, uMRC will
   let the user stay in chat for however many minutes given in the drop file.
   

  At this point, you should be ready to launch the door and join chat.


uMRC Client Usage:

When a user first launches the uMRC client door, they'll be given the option
to confirm the user name the door detected, or enter a custom one (in case the
BBS passed the user's real name to the door). After the user confirms their
name, they'll be shown a brief list of their default settings with the option
to change them.

Display name:

   The display name is the user's chatter name shown next to all their
   messages in chat.

   A default chatter name is formed with a randomized set of options:
   chatter name color, prefix, and suffix.

Default room:

   This is the room the user will automatically join when they enter
   chat. If left blank, "lobby" will be the default room.

Text color:

   This is the default color used for all of the user's messages. The
   user may also use the left and right arrows to cycle through color
   options while in-chat.

Chat sounds:

   Console beeps can optionally be heard any time the user's name
   is mentioned in chat. These beeps are disabled by default. They
   can be toggled on or off with the /sound command while in-chat.

Join Message:

   This is a short string that is sent to the chat room to announce
   that the user has entered the room. Pipe color codes are allowed.

Exit Message:

   This is a short string that is sent to the chat room to announce
   that the user has left the room. Pipe color codes are allowed.

Theme:

   This is a 2-line ANSI file in the "themes" subdirectory. The sysop
   can add/edit theme files as needed. The first 2 lines in the file 
   are used as the first and second line of the status bar.
   
   See the section About Themes for more information.

The user presses the Q key to save their options and quit to the
main menu.

User settings are saved the userdata subdirectory. One file per user,
named using their alias or username on the BBS. If a user's settings
ever need to be reset, simply delete (or rename) the file associated
with them.


Main Menu:

The main menu shows a short list of options and the current status
of the MRC Host as reported by umrc-bridge.


Options:

C Enter Chat:       Places the user into chat, automatically joining
                    their default room.

S Chatter Settings: Lets the user modify their options.

I Instructions:     Shows a list of basic chat commands, as listed in
                    the screens/help.ans file.

Q Quit:             Exits back to the BBS.


Basic Chat Usage:

Upon entering chat, the user will be greeted with the message of the day
and other messages from the MRC server.

Anything the user types starting with a forward slash (/) will be treated
as a chat command. For example, /help for a list of commands.

Anything else the user types will be sent to the room as a chat message
for others to read.

Basic room stats are shown near the bottom of the screen above the user's
text input, showing the current room, topic, user count, number of times
the user was mentioned, latency, and input buffer (max input: 140, with 
extended input up to 280 characters split in multiple messages). These stats 
update continuously throughout chat.

The door should let the user remain in chat up to the number of minutes
allowed by the BBS (unless -NOTIMEOUT is specified), and should not have 
an issue with any time spent idling.

The user types /quit or /q to exit chat and return to the main menu.


MRC Stats, as reported by umrc-bridge:

State:    ONLINE or OFFLINE. 60 seconds or less since last ping = ONLINE
BBSes:    Number of BBSes currently connected to the MRC host.
Rooms:    Current number of chat rooms.
Users:    Total number of users in all chat room.
Activity: NUL, LOW, MED, or HI, based on chatter activity.

umrc-bridge makes requests for server stats every 60 seconds and stores
them in the mrcstats.dat file for display elsewhere on the BBS.

The stats are separated by spaces and follow this order:
   1 - BBSES
   2 - Rooms
   3 - Users
   4 - Activity (0=NONE, 1=LOW, 2=MED, 3, HI)


About Themes:

Theme files are ANSI files located in the themes subdirectory. The first 2 lines
are the displayable status line, and may be edited as the sysop wishes.
   
Colors may optionally be customized by including the following below
the second line:

	TopicFg1      ... foreground color of the room & topic     
	TopicBg1      ... background color of the room & topic
	TopicFg2      ... foreground color of the # before the room
	TopicBg2      ... background color of the # before the room
	TopicFg3      ... foreground color of the : between the room and topic
	TopicBg3      ... background color of the : between the room and topic

	UserCountFg   ... foreground color of the user count
	UserCountBg   ... background color of the user count

	LatencyFg     ... foreground color of the latency stat
	LatencyBg     ... background color of the latency stat

	MentionsFg    ... foreground color of the mention counter
	MentionsBg    ... background color of the mention counter

	BufferFg1     ... foreground color of the input buffer stats
	BufferBg1     ... background color of the input buffer stats
	BufferFg2     ... foreground color of the / in the buffer stats
	BufferBg2     ... background color of the / in the buffer stats


Any other lines or blank lines are ignored.

The following standard OpenDoors strings are recognized as valid foreground 
colors:

	black               	bright black  
	blue                	bright blue  
	green               	bright green  
	cyan                	bright cyan  
	red                 	bright red  
	magenta             	bright magenta 
	brown               	bright yellow  
	grey                	bright white 


The following are recognized as valid background color strings:

	black  
	blue  
	green  
	cyan  
	red  
	magenta  
	brown  
	grey  


Bright white is used as the default foreground color, and black is the
default background.   

See the bitchx.ans or plate.ans files for example usage.

In addition to themes configurable via external .ANS files, there are also
several built-in dynamic themes which automatically span the width of the
terminal using any color the user specifies. The user may select them from
the settings menu, or by typing /theme *color in chat, where "color" is the
desired color. For example, /theme *blue sets a blue dynamic theme.


Meetups!

Now that your BBS offers MRC, here's where the most action is!

thE grAvY trAIn

Saturdays at 21h00 UK / 16h00 Eastern / 13h00 Pacific
Host: MeaTLoTioN
More info at: https://erb.pw

Type /meetups in chat for a current list of meetups.


Known Issues & Limitations:

At the time of this writing, when using the !ddial command, the MRC
host returns extraneous packets missing the BODY field. uMRC treats
these as invalid, since they contain fewer than 6 tildes (~). The
Synchronet mrc-connector service logs similar warnings for !ddial.


Future Plans:

As of this writing, I don't plan on making many changes or adding a lot of
extra features. Bugs will be fixed, and changes will be made to support
future changes to the MRC protocol, but that's about it.


Technical Notes:

uMRC is written in C, and was developed and compiled on Windows using
Microsoft Visual Studio Community 2022. The macOS binaries were compiled on
Tahoe using gcc (Clang).

uMRC makes extensive use of threading, both in umrc-bridge and umrc-client.
Separate threads are used for establishing connections to the MRC host,
listening for and handling client connections from local clients, and
handling user input while displaying incoming messages to the output window.

Secure SSL sockets are implemented using LibreSSL, a variant of OpenSSL. SSL
is used only from the umrc-bridge to the MRC host, while local umrc-client
connections to the umrc-bridge are made using standard TCP/IP sockets, using
the same port number as selected in the Setup program. The MRC host's SSL 
cert is validated against the host name URL, but this validation step can be 
skipped by specifying -S on the command line when starting umrc-bridge.

You should NOT have ports 5000/5001 open on your firewall/router, since
umrc-bridge makes OUTBOUND requests to the MRC host on ports 5000/5001.
If you leave these ports open on your end, then you may occasionally see
umrc-bridge log odd messages, caused by outside HTTP requests to your system.


Thanks, Acknowledgements, and Links:

Thanks to StackFault at The Bottomless Abyss BBS, MRC HQ!

https://bbs.bottomlessabyss.net
telnet://bbs.bottomlessabyss.net:2023
ssh://bbs.bottomlessabyss.net:2222


StingRay of A-Net Online: testing and feedback.

StingRay offers a wide array of BBSes and BBS-related services that all sysops
should avail themselves of. The main links here will get you on the path to
everything he offers.

https://a-net-online.lol/bbs/
telnet://a-net-online.lol
ssh://a-net-online.lol


X-Bit of x-big.org: testing and feedback.

X-Bit is a veteran sysop and league coordinator of the X-League (777) Inter-BBS
network which re-launched in 2025. If you're interested in joining the network,
check out these links below:

https://x-bit.org
telnet://x-bit.org
ssh://x-bit.org:22222

xbit also contributed the "l33t" and "stars" themes!


Exodus of The Titantic BBS: testing and feedback.

Exodus is the network coordinator of MetroNet and maintains Renegade BBS. He was
instrumental in confirming uMRC could run on DOS-based systems like Renegade.

https://www.rgbbs.info
telnet://ttb.rgbbs.info


Shurato of Shurato's Heavenly Sphere: testing and feedback.

Shurato runs perhaps the most unique and customized instance of EleBBS anywhere,
and is always happy to try running new things on his board.

https://shsbbs.net
telnet://shsbbs.net
for SSH, see: https://shsbbs.net/faq.html


Enjoy!

See you in chat!



Appendix A: Command Line Options

umrc-bridge:

   -V             Enable verbose logging. Display and log all packet strings.

   -Rn            Maximum consecutive reconnect attempts after the connection
                  to the host is lost. Default=0 (unlimited).
                  Usage: -R30 ... give up after 30 failed attempts in a row.
                  Note: until the first successful connection, umrc-bridge
                  gives up after 10 attempts regardless of this option.

   -Wn            Seconds to wait before each retry. Default=5.
                  Usage: -W10 ... wait 10 seconds between attempts.

   -S             Skip the SSL certificate check (only applies when SSL is
                  enabled). The connection is still encrypted, but the
                  host's identity is not verified. Use only for testing or
                  for a host with a self-signed certificate.

   -?             List available options and exit.


umrc-client:

   -L or -LOCAL   Launch in local mode as Sysop, without a drop file.
                  Local mode implies -NOTIMEOUT.

   -LCOLSn        Specify column width (local mode only).
                  Usage: -LCOLS132 ... 132 columns

   -LROWSn        Specify row height (local mode only).
                  Usage: -LROWS52 ... 52 rows

   -IPaddress     Specify the user's IP address (no space after "-IP").
                  Usage: -IP123.4.56.78

   -SKIPMENU      Skip the main menu on launch and place the user directly
                  into their default chat room. When the user leaves chat,
                  the door exits instead of returning to the menu.

   -NOTIMEOUT     While in chat, do not end the user's session when their
                  time limit runs out. Note that your BBS will still enforce
                  its own time limits, so check your BBS's documentation on
                  user time options.

   -?             Display the standard OpenDoors options and exit. (The
                  uMRC options are the ones listed above.)

   Other options, such as -D (drop file), -SOCKET and -SILENT, are handled
   by the OpenDoors library. See step 4 of the setup instructions.   
   
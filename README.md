**GenieCommander** is my replica of the GameGenie adapter cartridge for the SEGA Genesis — a device used to cheat in games via special codes.

![cartridge PCB](doc/cart_pcb.jpg "Cartridge PCB")

In terms of functionality, it is not a 100% replica; there are some differences from the original:
* :stopwatch: Faster checksum calculation, resulting in quicker game startup.
* :clipboard: 6 code slots, compared to 5 in the original.
* :satellite: Touch-sensitive mode switch with an LED indicator.
* :file_cabinet: Built-in database of games and their corresponding codes — no need to search for them online.
* :mag: Automatic detection of the game on the inserted cartridge.

# Technical Details

I do not own an original cartridge, but I was able to obtain its firmware dump and high-quality photos of the original circuit board, which was then reverse-engineered.

GameGenie hardware registers, which are mapped into the 68K address space, overlaying its own ROM (when the corresponding flag is set; see below):

|Address |Register          |Width (bits)|
|--------|------------------|:----------:|
|0x000000|control register 1|16          |
|0x000002|control register 2|16          |
|0x000004|slot #1 address   |32          |
|0x000008|slot #1 data      |16          |
|0x00000A|slot #2 address   |32          |
|0x00000E|slot #2 data      |16          |
|0x000010|slot #3 address   |32          |
|0x000014|slot #3 data      |16          |
|0x000016|slot #4 address   |32          |
|0x00001A|slot #4 data      |16          |
|0x00001C|slot #5 address   |32          |
|0x000020|slot #5 data      |16          |
|0x000022|checksum address  |32          |
|0x000026|checksum data     |16          |


Control Register 1 bits:  
   0:  R/W - 1 = slot #1 contains a valid code  
   1:  R/W - 1 = slot #2 contains a valid code  
   2:  R/W - 1 = slot #3 contains a valid code  
   3:  R/W - 1 = slot #4 contains a valid code  
   4:  R/W - 1 = slot #5 contains a valid code  
   5:  R/W - 1 = calculated checksum value for substitution is valid  
   6:  R - unknown, must be 0  
   7:  R - unknown, must be 0  
   8:  W - '1' = active cheat mode  
   9:  W - '1' = map GameGenie registers into the 68K address space  
   10: W - '1' = map the game ROM into the 68K address space  
   11-15: unknown (unused)  

Control Register 2 bits:  
   0: R/W – Initialization flag: set by software when a game is launched and checked during a (re)start to read previously entered codes from the device. Can be used to distinguish between a cold start (0) and a soft reset (1). 
   1–15: Unknown (unused)  

**Notes**:
* Control Register 1 at address **0x000000** is always available for **writing**, regardless of the state of bits [10:8]. This is necessary to allow the other registers to be mapped; it's not an issue, since this address holds a stack value read by the processor during initialization, and a regular game would never write to this ROM location.
* Bits **[7:6]** are read by the original firmware; they must be set to 0 for proper operation.
* Bits **[10:8]** have priorities over each other: the original firmware sets all three bits before starting a game, which keeps the registers inaccessible during gameplay, even though bit 9 is set. Since I do not have a physical copy, I cannot determine their exact behavior.
* It is assumed that bits **[10:8]** are automatically cleared upon a restart (the **/VRES** signal).
* The checksum address in the ROM header is fixed (**0x18E**); nevertheless, the firmware writes it to the corresponding register every time the game is launched.


The whole cheat process is quite simple: each entered code represents an encoded address-value pair. The GameGenie firmware decodes it and writes the data into the corresponding cartridge registers. Finally, the program sets an "active mode" flag and launches the game by performing an unconditional jump to address 0x000002. During gameplay, whenever one of these addresses is accessed, GameGenie intercepts it and replaces the value from the cartridge ROM with the new, patched value.
![Flow chart](doc/flow-chart.png "Flow chart")

Since the "standard" checksum in the ROM header is calculated by simply summing all the ROM words within a specific range (defined in the header), the calculation process can be optimized: instead of recalculating the entire sum, you can take original checksum, subtract original ROM values at the patched addresses, and then add new, replacement values. This significantly speeds up game startup.  
The checksum address is fixed, so it can be "hardcoded" into the CPLD firmware, requiring only 16 bits to store the new checksum value. Because the GameGenie operates exclusively within the ROM address space (0x000000–0x3F0000), only 21 bits are needed to store an address (derived from a 24-bit address bus, excluding 2 MSBs and 1 LSB).  

# Hardware

The [project file](pcb/rev.0/GenieCommander_MD.epro2) can be opened using the [EasyEDA Pro](https://pro.easyeda.com/editor).  
Click on "File"-> "Import" -> "EasyEDA(Professional)..." to import project file.

Initially, I planned to use an Altera EPM240, which seemed to have sufficient capacity. But as it turned out, fitting everything into 240 cells is only possible if you scale back the functionality — specifically, by limiting it to just 4 cheat-code slots. So I had to switch to a higher-capacity Altera EPM570.  
Instead of a mechanical switch used in the original design to enable or disable cheats during gameplay, I opted for a touch-sensor button solution based on the TTP223 chip. This reduces cartridge wiggle in console's slot and avoids unnecessary drilling into the cartridge shell (though a hole for an indicator is still needed). You can buy ready-made touch sensor’s antenna on [AliExpress](https://aliexpress.ru/item/1005007575111958.html). To prevent the touch button from behaving erratically, it is essential to solder a 24–27 pF capacitor (C16).  
The board supports a maximum flash memory size of 8 Mbit (1 MB) in an SOP-44 package for storing the firmware. The actual size of current version is well below 256 kB, with plenty of room to spare.

* PCB thickness: 1.6mm
* Hard Gold or ENIG surface finish is recommended.
* Don't forget to opt for 45 degrees edge champfer when placing order on PCB manufacturer site.

# Firmware

A list of known GameGenie codes is embedded directly into the firmware, so you wouldn't have to look them up every single time. I found two websites online containing GameGenie code lists:
1. Something akin to an "official" database: <https://gamegenie.com/cheats/gamegenie/genesis/index.html>
2. A list of codes for bypassing region locks: <https://gamefaqs.gamespot.com/genesis/916377-genesis/faqs/60595>

Since the list of games turned out to be quite long, it made sense to have inserted game automatically identified and selected from the list (based on the checksum value found in ROM header). Of course, the option to manually select a game or enter a custom code remains available.

Development was done using **SGDK** version 2.00, using **Code::Blocks** as an IDE. To save space, I barely used the **SGDK** library itself — only the routines required for resource decompression. I also adjusted the compiler settings in custom makefile to optimzie for size of the output ROM file. Essentially, only the compiler, resource build system, and a few constant definitions and routines are used.
As for cheat database, the goal was to consolidate all known cheats into a single text file, making it easy to add new entries or make modifications. This file is also  serves as a source for generating binary and program source files required to build the firmware, using special utility program named **GenieTool**. To simplify parsing of the file and keep it human-readable, JSON format was chosen. The database file format is as follows:
```
{
    "version": "1.0",  /*database version*/
    "records" : [
        {
            "title": "Game Title",
            "file": "relative path to the ROM file",  /*for checksum association*/
            "files": [
                "Game Title (Europe).gen",
                "Game Title (Japan).gen",
                ...
            ],  /*Multiple files for checksum association; used when the same cheats apply to all versions*/
            "otherFiles": [
                "Game Title (Europe).gen",
                "Game Title (Japan).gen",
                ...
            ], /*Potentially compatible game versions (require verification)*/
            "regions": [ "E", "J", … ], /*list of regions*/
            "master": "CCCC-CCCC", /*master code, if applicable (required for other cheats for this game to function)*/
            "cheats": [
                { "AAAA-AAAA": "Cheat description" },
                { "AAAA-AAAA|BBBB-BBBB": "This cheat requires two codes"} /*allowed delimiters include '+', ',', ';', and '|'*/
            ]
        },
        { /* For games with mutually exclusive cheats */
            "mutexes": [  /*only the cheats from one range out of two can be active at a time*/
                { "ranges": [{ "from": 1, "to": 2 }, { "from": 3, "to": 4 }] },
                ….
            ],
            "sets": [  /*only one cheat from the specified range can be active at a time*/
                {"from": 5, "to": 6},
                …
            ],
            "cheats": [
                { "n": 1, "EEEE-EEEE": "Player 1 gets 10 points for every hit" },
                { "n": 2, "JJJJ-JJJJ": "Player 2 gets 10 points for every hit" },
                { "n": 3, "KKKK-KKKK": "Any hit on an opponent is worth 20 points" },
                { "n": 4, "YYYY-YYYY": "Any damage taken from an opponent is worth 20 points" },
                { "n": 5, "AAAA-AAAA": "Start the game with 10 lives" },
                { "n": 6, "BBBB-AAAA": "Start the game with 20 lives" },
                ….
            ]
        },
        {  /* For games with multiple revisions (the list of cheats is the same for all, but the codes differ) */
            "revisions": [ "A", "B", ... ],  /*List of revisions*/
            "revFiles": [  /*Files used to associate checksums with each revision*/
                { "A": "Game Title (Rev A).gen" },
                { "B": "Game Title (Rev B).gen" },
                ...
            ],
            "masters": [
                { "A": "AJCA-AA2L" },  /*Master code for revision A*/
                { "B": "RECT-A6VE" },  /*Master code for revision B*/
                …
            ],
            "cheats": [
                { "r": "A", "KKKK-KKKK": "Invincibility for player 1" },
                { "r": "B", "GGGG-GGGG": "" },  /*No description required*/
                …
                { "r": "A", "FFFF-FFFF": "Invincibility for player 2" },
                { "r": "B", "TTTT-TTTT": "" },  /*No description required*/
                …
            ]
        },
        …
    ]
}
```
**Notes:**
* Cheat number (`"n": n`) is mandatory only if the game entry has `sets` and/or `mutexes` parameters.
* If `otherFiles` parameter is set, compatibility of these files with the file(s) specified by the `file` or `revFiles` parameter is verified: for each code, the system checks the value in the ROM at a target address, as well as at the addresses immediately preceding and following it. If the check passes for all codes, the file's checksum is added to the list as compatible.
* Parameters `otherFiles` and `files` are mutually exclusive.
* The `regions` parameter is required if the game title is the same for different regions but the cheat lists differ (to prevent game title collisions).

# **GenieTool** utility

Command-line utility **GenieTool** can be used not only to generate the necessary project files from a code database file but also to convert codes between the **GameGenie** format and a raw **address:value** format.

## Creating project files:
`GenieTool.exe  --generate -d <database file> -R <ROMs base folder> -P <project base folder> [-c <cache file>] [-N <database name>]`  
`database file` – the path to the source file containing the list of cheat codes in JSON format.  
`ROMs base folder` – path to the folder containing the ROM set  
`project base folder` – path to the root folder of the **SGDK** project  
`cache file` – path to the ROM set cache file  
`database name` – name of the database within the resources (defaults to the source filename without the extension)  

## Converting **GameGenie** codes:
`GenieTool.exe --convert <address:value>` converts a code from **address:value** format (in hexadecimal) to **GameGenie** format (8 letters)  
`GenieTool.exe --convert <address:value>` converts a code from **GameGenie XXXX-XXXX** format to ***address:value** format.  

Format of the input code is detected automatically.

To disable colored text output in either use case, you can use the `--nocolors` parameter.

The cache file contains a list of ROM filenames along with corresponding checksums and data values at specific code addresses, used to verify compatibility. Essentially, it serves as a substitute for the actual ROM files on the disk. This makes it easier to add new games to the database; otherwise, you would have to keep the entire ROM set on disk just to update the project.

# Instructions

Upon launch, the program's main screen looks like this:  
![Main screen](doc/main_screen.png "Main screen")  
On left side of the screen, there are 6 fields for entering cheat codes in **GameGenie** format. Code characters are entered using an on-screen keyboard. Focus indicator (a red square) is moved using **D-pad**. Once you have selected a desired character and pressed **"A"** button, that character is inserted into the edit field at a cursor's position (indicated by a blinking line), and the cursor then advances to the next position. **"C"** button deletes character at the cursor's position; if there is no character there, it moves the cursor back one position and deletes preceding character. To move the cursor, you can use the **D-pad** arrows while holding down the **"B"** button, or simply move the focus to the desired position and press the **"A"** button.  
To clear the entire code field where the cursor is currently located, hold down **"B"** and **"C"** buttons for about 1 second.  
To clear all fields at once, hold down **"A"**, **"B"**, and **"C"** buttons for about 2 seconds.  
To toggle checksum override flag, use **D-pad** arrows to move the focus to the **[ ]** field and press **"A"** button. An **"X"** symbol indicates that the flag is active.  
**Start** button opens the main menu.  
![Main menu](doc/main_menu.png "Main menu")  
Menu items are selected using **Up/Down** buttons; holding **"B"** button while pressing **Up/Down** jumps directly to the first or last menu item, respectively.  
Press **Start** or **"A"** button to activate the selected item.  
**"C"** button returns you to the main screen.  
Menu item functions:  
`Start game` – launches inserted game with entered cheats. If any code is incomplete, or if two or more codes share the same memory address, the game will not launch, and an error message will appear.  
`Open database` – displays built-in list of games and their corresponding cheats.  
`Show header` – displays ROM header information for the inserted game.  
`About` – displays information about the program version, as well as the number of games and cheats contained in the database.  

Game selection screen:  
![Games list when game is found](doc/games_list_found.png "Games list when game is found")  
Upon startup, firmware attempts to automatically identify inserted game by checking ROM checksum found in the header. If the checksum is found in the built-in database, only that specific game will appear in the list. However, because the checksum calculation algorithm is very simple — it is literally just a sum — different ROMs may share the same value. In such cases, two or more games will appear in the list.  
To view the entire list of games, regardless of detected game, disable `Filter by checksum` option by pressing **"A"** button.  
![Full games list](doc/games_list_full.png "Full games list")  
Navigating the list: use **Up/Down** buttons to move one item up or down; hold **"B"** button while pressing **Up/Down** to move one page (7 items) up or down; press **Left** to jump to the beginning of the list, or **Right** to jump to the end.  
Press **"C"** button to return to the main screen.  
Press the **Start** button to select a game and proceed to cheat selection screen.  
![Cheat select](doc/cheat_select.png "Cheat select")  
The top of the screen displays number of available cheat slots versus number of slots required for the selected cheat (a single cheat may consist of one or more individual codes). Below it there is a list of cheats available for the current game. Cheats that can be selected are shown in white. Selected cheats appear in yellow and are marked with an `*` in the column to the left of the list. If a cheat cannot be selected—either because there are not enough empty slots or because it is incompatible with other currently selected cheats — it will appear in gray and will be marked with an `X` in the left-hand column.  
A field directly beneath the list displays a description of a selected cheat (useful if the description does not fit within list row). Further down, a **GameGenie** codes for the selected cheat are shown.  
Navigating the list is done in similiar manner to games list on previous screen.  
**"C"** button returns you to the main screen without saving any changes.  
**Start** button applies your changes and returns you to the main screen.  

# AI disclosure

![No AI](doc/no_ai_sign_100x100.png "No AI")  
I did not use generative AI in this project. All the software code was written by me. The illustrations were created by human artists.

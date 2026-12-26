/* Layout of a .app file: this header, the program, then a list of the words in it
 * that hold addresses. The system adds the load address to those, so an app does
 * not care where in memory it ends up. Written by sdk/build.py. */
#pragma once
#define APP_MAGIC 0x31505041     /* "APP1" */
#define API_VERSION 4
typedef struct {
    unsigned magic;
    unsigned api;        /* the oldest system version it needs */
    unsigned program;    /* bytes */
    unsigned zeroed;     /* bytes of cleared memory after the program */
    unsigned relocs;     /* how many */
    unsigned main;       /* where app_main is in the program */
    unsigned sum;        /* of all bytes after the header */
    unsigned memory;     /* bytes of the song cache it wants besides, since version 3 */
} AppHeader;

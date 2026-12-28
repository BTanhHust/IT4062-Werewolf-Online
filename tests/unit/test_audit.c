#define _POSIX_C_SOURCE 200809L
#include "audit.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

int main(void)
{
    char path[] = "/tmp/ww-audit-XXXXXX";
    int fd = mkstemp(path);
    assert(fd != -1);
    close(fd);
    ww_actor a = {.connection=7, .account=3, .room=42};
    assert(ww_audit_open(NULL)==0);
    ww_audit_command(a,"LOGIN private secret","OK LOGGED_IN private\n");
    ww_audit_event(a,"CONNECT","ACCEPT");
    assert(ww_audit_open("/dev/null/not-a-file")==-1);
    assert(ww_audit_open(path)==0);
    ww_audit_event(a,"CONNECT","ACCEPT");
    ww_audit_command(a,"REGISTER Alice Secret123","OK REGISTERED Alice\n");
    ww_audit_command(a,"LOGIN Alice Secret123","ERR INVALID_CREDENTIALS\n");
    ww_audit_command(a,"CHAT private message","OK SENT 1\n");
    ww_audit_command(a,"ECHO private","OK ECHO private\n");
    ww_audit_command(a,"SEER_CHECK 181818","OK SEER WOLF\n");
    ww_audit_command(a,"LOGINextra private","ERR UNKNOWN_COMMAND\n");
    ww_audit_command(a,"VOTE 181818","ERR MALFORMED extra\n");
    ww_game g = {.room_id=42, .phase=WW_PHASE_NIGHT, .round=1, .count=6};
    ww_audit_step(&g);
    g.phase=WW_PHASE_GAME_OVER;
    g.winner=WW_WIN_VILLAGE;
    ww_audit_step(&g);
    ww_audit_close();
    assert(ww_audit_open(path)==0);
    ww_audit_event(a,"DISCONNECT","EOF");
    ww_audit_close();
    FILE *f=fopen(path,"r");
    assert(f);
    char text[4096]={0};
    size_t n=fread(text,1,sizeof text-1,f);
    assert(n>0 && feof(f));
    fclose(f);
    assert(unlink(path)==0);
    assert(strstr(text,"conn=7 uid=3 room=42 event=CONNECT reason=ACCEPT"));
    assert(strstr(text,"cmd=LOGIN result=ERR code=INVALID_CREDENTIALS"));
    assert(strstr(text,"cmd=UNKNOWN result=ERR code=UNKNOWN_COMMAND"));
    assert(strstr(text,"cmd=PRIVATE result=OK"));
    assert(strstr(text,"cmd=VOTE result=ERR code=OTHER"));
    assert(strstr(text,"event=PHASE round=1 phase=NIGHT stage=ACTIONS"));
    assert(strstr(text,"event=GAME_OVER") && strstr(text,"winner=VILLAGE"));
    assert(strstr(text,"event=DISCONNECT reason=EOF"));
    assert(!strstr(text,"Alice") && !strstr(text,"private") && !strstr(text,"Secret123"));
    assert(!strstr(text,"181818") && !strstr(text,"SEER") && !strstr(text,"WOLF"));
    puts("test_audit passed");
    return 0;
}

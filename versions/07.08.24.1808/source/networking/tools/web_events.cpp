/*
WEB_EVENTS.CPP

What the two script functions that report a cheater to the web still do in the game for the PC: nothing. The name of the file is ours.
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "text/unicode.h"

/* ---------- prototypes */

void test_web_event_local_cheater(void);
void test_web_event_remote_cheater(char const *gamertag);

/* ---------- code */

void test_web_event_local_cheater(void)
{
	wchar_t description[512] = { 0 };
}

void test_web_event_remote_cheater(char const *gamertag)
{
	wchar_t name[512];

	ascii_string_to_wchar_string(gamertag, name, NUMBEROF(name));
}

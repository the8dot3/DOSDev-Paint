/* TKGHOST.H - what a test on Linux can do with TKG's pretend machine
 * (TKGHOST.C): queue keys and mouse moves, and look at the screen.
 * Part of TK, the DOSDev Toolkit. Free for any use: see LICENSE. */
#ifndef TKGHOST_H
#define TKGHOST_H
void tkg_host_reset(void);                     /* an empty script, the mouse at 0, 0 */
void tkg_host_key(int k);                      /* one key (TK's codes) */
void tkg_host_keys(const char *text);          /* each character as a key */
void tkg_host_mouse(int x, int y, int buttons);/* the mouse is here, with these buttons down */
void tkg_host_click(int x, int y);             /* the left button down and up */
void tkg_host_wheel(int steps);
void tkg_host_wait(unsigned long ms);          /* time passes (now, not in the script) */
void tkg_host_shot(const char *name);          /* at this point, save the screen as a PPM picture */
int  tkg_host_save(const char *name);          /* save it now */
int  tkg_host_shows(void);                     /* how many times the screen was shown */
int  tkg_host_left(void);                      /* steps of the script not yet used */
const unsigned *tkg_host_screen(void);         /* what is on the screen */
#endif

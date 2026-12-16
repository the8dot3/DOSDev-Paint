/* DLTKG.H: the Learner in a program made with TKG, the graphics
 * toolkit.
 *
 * One call, as DLTK.H's for a text program. dl_tkg_learner(folder)
 * puts the Learner over the program: the lesson of `folder` if it has
 * one, else the list of everything there is to read. It returns when
 * the reader leaves, with Esc or Alt+L, and remembers what was showing
 * for the next call.
 *
 * To use it: compile DL.C and DLTKG.C in with the program, and call
 * dl_tkg_learner from a key (Alt+L, in DOSDev's programs) and from the
 * Help menu. The program must have called tkg_init.
 *
 * zlib licence: see LICENSE. */
#ifndef DLTKG_H
#define DLTKG_H

/* `folder` is where the work is: the project's folder. NULL or "":
 * the shelf alone. */
void dl_tkg_learner(const char *folder);

/* Lets go of what the Learner keeps (at the program's end; optional). */
void dl_tkg_done(void);

#endif

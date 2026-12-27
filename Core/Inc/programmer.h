#ifndef PROGRAMMER_H
#define PROGRAMMER_H

/* Synchronous dispatch from the main loop, never from a USB callback. */
void Programmer_Execute(const char *command);

#endif

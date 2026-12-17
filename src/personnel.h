/* loading.h
   Header for PERSONNEL mode commands.
*/

#ifndef PERSONNEL_H
#define PERSONNEL_H

#include "state.h"

void claim_command(int client_fd, Username *currentUser, int bunk_id);
void kit_command(int client_fd, Username *currentUser);
void personnel_status_command(int client_fd, Username *currentUser);

#endif // PERSONNEL.H
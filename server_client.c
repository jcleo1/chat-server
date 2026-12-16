#include "server.h"
#include <stdarg.h>

#define DEFAULT_ROOM "Lobby"

// USE THESE LOCKS AND COUNTER TO SYNCHRONIZE
extern int numReaders;
extern pthread_mutex_t rw_lock;
extern pthread_mutex_t mutex;

extern struct node *head;     // all connected users
extern struct room *rooms;    // all rooms
extern struct dm *dms;        // all direct connections

extern char *server_MOTD;

/////////////////////////////////////////////////////////
// Readers-writers synchronization (readers preference).
// Many threads may read the shared lists at once; a writer
// gets exclusive access.
/////////////////////////////////////////////////////////
static void start_read(void) {
   pthread_mutex_lock(&mutex);
   numReaders++;
   if(numReaders == 1)
      pthread_mutex_lock(&rw_lock);   // first reader locks out writers
   pthread_mutex_unlock(&mutex);
}

static void end_read(void) {
   pthread_mutex_lock(&mutex);
   numReaders--;
   if(numReaders == 0)
      pthread_mutex_unlock(&rw_lock); // last reader lets writers in
   pthread_mutex_unlock(&mutex);
}

static void start_write(void) {
   pthread_mutex_lock(&rw_lock);
}

static void end_write(void) {
   pthread_mutex_unlock(&rw_lock);
}

/////////////////////////////////////////////////////////
// Helpers
/////////////////////////////////////////////////////////

char *trimwhitespace(char *str)
{
  char *end;

  // Trim leading space
  while(isspace((unsigned char)*str)) str++;

  if(*str == 0)  // All spaces?
    return str;

  // Trim trailing space
  end = str + strlen(str) - 1;
  while(end > str && isspace((unsigned char)*end)) end--;

  // Write new null terminator character
  end[1] = '\0';

  return str;
}

// send a formatted reply to one client, followed by the prompt
static void reply(int client, const char *fmt, ...) {
   char out[MAXBUFF];
   va_list ap;
   va_start(ap, fmt);
   int n = vsnprintf(out, sizeof(out), fmt, ap);
   va_end(ap);
   if(n < 0) n = 0;
   if(n >= (int)sizeof(out)) n = sizeof(out) - 1;
   snprintf(out + n, sizeof(out) - n, "\nchat>");
   send(client, out, strlen(out), 0);
}

// appends text to buf without overflowing it
static void append(char *buf, size_t size, const char *fmt, ...) {
   size_t len = strlen(buf);
   if(len >= size - 1) return;
   va_list ap;
   va_start(ap, fmt);
   vsnprintf(buf + len, size - len, fmt, ap);
   va_end(ap);
}

// remove a client from every data structure (rooms, DMs, users)
static void remove_client(int client) {
   start_write();
   struct node *u = findUBySocket(head, client);
   if(u != NULL)
      printf("%s (socket %d) left the server\n", u->username, client);
   removeFromAllRooms(rooms, client);
   removeAllDMs(&dms, client);
   head = removeU(head, client);
   end_write();
}

/*
 *Main thread for each client.  Receives all messages
 *and passes the data off to the correct function.  Receives
 *a pointer to the file descriptor for the socket the thread
 *should listen on
 */
void *client_receive(void *ptr) {
   int client = *(int *) ptr;  // socket
   free(ptr);                  // allocated by main() for this thread

   int received, i;
   char buffer[MAXBUFF], sbuffer[MAXBUFF];  //data buffer
   char tmpbuf[MAXBUFF + 64];  //data temp buffer
   char cmd[MAXBUFF], username[NAME_LEN];
   char *arguments[80];

   send(client , server_MOTD , strlen(server_MOTD) , 0 ); // Send Welcome Message of the Day.

   // Creating the guest user name
   snprintf(username, sizeof(username), "guest%d", client);

   start_write();
   head = insertFirstU(head, client , username);

   // Add the GUEST to the DEFAULT ROOM (i.e. Lobby)
   struct room *lobby = findRoom(rooms, DEFAULT_ROOM);
   if(lobby == NULL)
      lobby = createRoom(&rooms, DEFAULT_ROOM);
   addMember(lobby, client);
   end_write();

   printf("%s connected and joined %s\n", username, DEFAULT_ROOM);

   while (1) {

      // read() returns 0 when the client hangs up and -1 on error
      if ((received = read(client , buffer, MAXBUFF - 1)) <= 0) {
         remove_client(client);
         close(client);
         break;
      }

      buffer[received] = '\0';
      strcpy(cmd, buffer);
      strcpy(sbuffer, buffer);

      /////////////////////////////////////////////////////
      // we got some data from a client

      // 1. Tokenize the input in buf (split it on whitespace)
      //    (telnet ends lines with \r\n, so treat those as whitespace too)
      i = 0;
      arguments[i] = strtok(cmd, " \t\r\n");
      while(arguments[i] != NULL && i < 79) {
         arguments[++i] = strtok(NULL, " \t\r\n");
      }
      arguments[79] = NULL;

      // Arg[0] = command
      // Arg[1] = user or room

      // blank line: just show the prompt again
      if(arguments[0] == NULL) {
         send(client, "chat>", 5, 0);
         continue;
      }

      /////////////////////////////////////////////////////
      // 2. Execute command
      if(strcmp(arguments[0], "create") == 0)
      {
         printf("create room: %s\n", arguments[1] ? arguments[1] : "(none)");

         if(arguments[1] == NULL) {
            reply(client, "Usage: create <room>");
         } else if(strlen(arguments[1]) >= NAME_LEN) {
            reply(client, "Room name must be under %d characters.", NAME_LEN);
         } else {
            start_write();
            struct room *r = createRoom(&rooms, arguments[1]);
            end_write();

            if(r != NULL)
               reply(client, "Room '%s' created. Type 'join %s' to enter it.", arguments[1], arguments[1]);
            else
               reply(client, "Room '%s' already exists.", arguments[1]);
         }
      }
      else if (strcmp(arguments[0], "join") == 0)
      {
         printf("join room: %s\n", arguments[1] ? arguments[1] : "(none)");

         if(arguments[1] == NULL) {
            reply(client, "Usage: join <room>");
         } else {
            int result; // 0 = joined, 1 = no such room, 2 = already in it
            start_write();
            struct room *r = findRoom(rooms, arguments[1]);
            if(r == NULL)               result = 1;
            else if(addMember(r, client)) result = 0;
            else                        result = 2;
            end_write();

            if(result == 0)      reply(client, "You joined room '%s'.", arguments[1]);
            else if(result == 1) reply(client, "Room '%s' does not exist. Use 'create %s' first.", arguments[1], arguments[1]);
            else                 reply(client, "You are already in room '%s'.", arguments[1]);
         }
      }
      else if (strcmp(arguments[0], "leave") == 0)
      {
         printf("leave room: %s\n", arguments[1] ? arguments[1] : "(none)");

         if(arguments[1] == NULL) {
            reply(client, "Usage: leave <room>");
         } else {
            int result; // 0 = left, 1 = no such room, 2 = not a member
            start_write();
            struct room *r = findRoom(rooms, arguments[1]);
            if(r == NULL)                   result = 1;
            else if(removeMember(r, client)) result = 0;
            else                            result = 2;
            end_write();

            if(result == 0)      reply(client, "You left room '%s'.", arguments[1]);
            else if(result == 1) reply(client, "Room '%s' does not exist.", arguments[1]);
            else                 reply(client, "You are not in room '%s'.", arguments[1]);
         }
      }
      else if (strcmp(arguments[0], "connect") == 0)
      {
         printf("connect to user: %s \n", arguments[1] ? arguments[1] : "(none)");

         if(arguments[1] == NULL) {
            reply(client, "Usage: connect <user>");
         } else {
            int result; // 0 = ok, 1 = no such user, 2 = self, 3 = already connected
            int target = -1;
            start_write();
            struct node *u = findU(head, arguments[1]);
            if(u == NULL)                   result = 1;
            else if(u->socket == client)    result = 2;
            else if(addDM(&dms, client, u->socket)) { result = 0; target = u->socket; }
            else                            result = 3;
            char me[NAME_LEN] = "";
            struct node *self = findUBySocket(head, client);
            if(self) strcpy(me, self->username);
            end_write();

            if(result == 0) {
               reply(client, "You are now directly connected to %s.", arguments[1]);
               // let the other user know
               snprintf(tmpbuf, sizeof(tmpbuf), "\n*** %s connected to you (DM) ***\nchat>", me);
               send(target, tmpbuf, strlen(tmpbuf), 0);
            }
            else if(result == 1) reply(client, "User '%s' is not online.", arguments[1]);
            else if(result == 2) reply(client, "You cannot connect to yourself.");
            else                 reply(client, "You are already connected to %s.", arguments[1]);
         }
      }
      else if (strcmp(arguments[0], "disconnect") == 0)
      {
         printf("disconnect from user: %s\n", arguments[1] ? arguments[1] : "(none)");

         if(arguments[1] == NULL) {
            reply(client, "Usage: disconnect <user>");
         } else {
            int result; // 0 = ok, 1 = no such user, 2 = not connected
            start_write();
            struct node *u = findU(head, arguments[1]);
            if(u == NULL)                              result = 1;
            else if(removeDM(&dms, client, u->socket)) result = 0;
            else                                       result = 2;
            end_write();

            if(result == 0)      reply(client, "You are no longer connected to %s.", arguments[1]);
            else if(result == 1) reply(client, "User '%s' is not online.", arguments[1]);
            else                 reply(client, "You are not connected to %s.", arguments[1]);
         }
      }
      else if (strcmp(arguments[0], "rooms") == 0)
      {
         printf("List all the rooms\n");

         // put list of rooms into buffer to send to client
         buffer[0] = '\0';
         append(buffer, sizeof(buffer), "Rooms (* = you are in it):\n");

         start_read();
         struct room *r = rooms;
         while(r != NULL) {
            append(buffer, sizeof(buffer), " %c %s (%d user%s)\n",
                   isMember(r, client) ? '*' : ' ',
                   r->name, countMembers(r), countMembers(r) == 1 ? "" : "s");
            r = r->next;
         }
         end_read();

         strcat(buffer, "\nchat>");
         send(client , buffer , strlen(buffer) , 0 ); // send back to client
      }
      else if (strcmp(arguments[0], "users") == 0)
      {
         printf("List all the users\n");

         // put list of users into buffer to send to client
         buffer[0] = '\0';
         append(buffer, sizeof(buffer), "Users online:\n");

         start_read();
         struct node *u = head;
         while(u != NULL) {
            append(buffer, sizeof(buffer), "   %s", u->username);
            if(u->socket == client)
               append(buffer, sizeof(buffer), " (you)");
            else {
               if(isDM(dms, client, u->socket))
                  append(buffer, sizeof(buffer), " [DM]");
               if(shareRoom(rooms, client, u->socket))
                  append(buffer, sizeof(buffer), " [same room]");
            }
            append(buffer, sizeof(buffer), "\n");
            u = u->next;
         }
         end_read();

         strcat(buffer, "\nchat>");
         send(client , buffer , strlen(buffer) , 0 ); // send back to client
      }
      else if (strcmp(arguments[0], "login") == 0)
      {
         // rename their guestID to username. Rooms and DMs store the
         // socket, so they automatically show the updated username.
         if(arguments[1] == NULL) {
            reply(client, "Usage: login <username>");
         } else if(strlen(arguments[1]) >= NAME_LEN) {
            reply(client, "Username must be under %d characters.", NAME_LEN);
         } else {
            int result; // 0 = ok, 1 = taken
            char old[NAME_LEN] = "";
            start_write();
            struct node *other = findU(head, arguments[1]);
            struct node *self  = findUBySocket(head, client);
            if(other != NULL && other != self) {
               result = 1;
            } else {
               result = 0;
               if(self != NULL) {
                  strcpy(old, self->username);
                  strcpy(self->username, arguments[1]);
               }
            }
            end_write();

            if(result == 0) {
               printf("%s logged in as %s\n", old, arguments[1]);
               reply(client, "Logged in as %s.", arguments[1]);
            } else {
               reply(client, "Username '%s' is already taken.", arguments[1]);
            }
         }
      }
      else if (strcmp(arguments[0], "help") == 0 )
      {
         sprintf(buffer, "login <username> - \"login with username\" \ncreate <room> - \"create a room\" \njoin <room> - \"join a room\" \nleave <room> - \"leave a room\" \nusers - \"list all users\" \nrooms - \"list all rooms\" \nconnect <user> - \"connect to user\" \ndisconnect <user> - \"disconnect from user\" \nexit or logout - \"exit chat\" \n\nchat>");
         send(client , buffer , strlen(buffer) , 0 ); // send back to client
      }
      else if (strcmp(arguments[0], "exit") == 0 || strcmp(arguments[0], "logout") == 0)
      {
         //Remove the initiating user from all rooms and direct connections, then close the socket descriptor.
         const char *bye = "Goodbye!\n";
         send(client, bye, strlen(bye), 0);
         remove_client(client);
         close(client);
         break;
      }
      else {
         /////////////////////////////////////////////////////////////
         // 3. sending a message

         // send a message in the following format followed by the promt chat> to the appropriate receipients based on rooms, DMs
         // ::[userfrom]> <message>
         char *msg = trimwhitespace(sbuffer);

         start_read();
         struct node *self = findUBySocket(head, client);
         snprintf(tmpbuf, sizeof(tmpbuf), "\n::%s> %s\nchat>",
                  self ? self->username : "unknown", msg);

         int delivered = 0;
         struct node *currentUser = head;
         while(currentUser != NULL) {
            int s = currentUser->socket;
            // dont send to yourself; only to users sharing a room or a DM
            if(s != client && (shareRoom(rooms, client, s) || isDM(dms, client, s))) {
               send(s , tmpbuf , strlen(tmpbuf) , 0 );
               delivered++;
            }
            currentUser = currentUser->next;
         }
         end_read();

         if(delivered == 0)
            reply(client, "(nobody received that - join a room or connect to a user)");
         else
            send(client, "chat>", 5, 0);
      }

      memset(buffer, 0, sizeof(buffer));
   }

   return NULL;
}

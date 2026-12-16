#ifndef LIST_H
#define LIST_H

#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <string.h>

#define NAME_LEN 30

/////////////////// USERLIST //////////////////////////
// One node per connected user. Also reused as the
// member list of a room (only the socket is meaningful there).
struct node {
   char username[NAME_LEN];
   int socket;
   struct node *next;
};

/////////////////// ROOMLIST //////////////////////////
struct room {
   char name[NAME_LEN];
   struct node *members;      // users in this room (by socket)
   struct room *next;
};

/////////////////// DIRECT CONNECTIONS ////////////////
// A DM is an undirected link between two sockets.
struct dm {
   int a;
   int b;
   struct dm *next;
};

// ---- users ----
//insert node at the first location
struct node* insertFirstU(struct node *head, int socket, char *username);
//find a node with given username
struct node* findU(struct node *head, char* username);
//find a node with given socket
struct node* findUBySocket(struct node *head, int socket);
//remove the node with the given socket, returns new head
struct node* removeU(struct node *head, int socket);
//free the whole user list
void freeUsers(struct node *head);

// ---- rooms ----
struct room* findRoom(struct room *rooms, char *name);
//returns the new room, or NULL if it already exists / bad name
struct room* createRoom(struct room **rooms, char *name);
bool isMember(struct room *r, int socket);
//returns true if added, false if already a member
bool addMember(struct room *r, int socket);
//returns true if removed, false if not a member
bool removeMember(struct room *r, int socket);
void removeFromAllRooms(struct room *rooms, int socket);
//true if the two sockets share at least one room
bool shareRoom(struct room *rooms, int a, int b);
int countMembers(struct room *r);
void freeRooms(struct room *rooms);

// ---- direct connections ----
bool isDM(struct dm *dms, int a, int b);
bool addDM(struct dm **dms, int a, int b);
bool removeDM(struct dm **dms, int a, int b);
void removeAllDMs(struct dm **dms, int socket);
void freeDMs(struct dm *dms);

#endif

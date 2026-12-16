#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <string.h>
#include "list.h"

/////////////////////////////////////////////////////////
//                      USERS
/////////////////////////////////////////////////////////

//insert link at the first location
struct node* insertFirstU(struct node *head, int socket, char *username) {

   if(findU(head,username) == NULL) {

      //create a link
      struct node *link = (struct node*) malloc(sizeof(struct node));
      if(link == NULL) return head;

      link->socket = socket;
      strncpy(link->username, username, NAME_LEN - 1);
      link->username[NAME_LEN - 1] = '\0';

      //point it to old first node
      link->next = head;

      //point first to new first node
      head = link;
   }
   else
      printf("Duplicate: %s\n", username);

   return head;
}

//find a link with given user
struct node* findU(struct node *head, char* username) {
   struct node *current = head;
   while(current != NULL) {
      if(strcmp(current->username, username) == 0)
         return current;
      current = current->next;
   }
   return NULL;
}

//find a link with given socket
struct node* findUBySocket(struct node *head, int socket) {
   struct node *current = head;
   while(current != NULL) {
      if(current->socket == socket)
         return current;
      current = current->next;
   }
   return NULL;
}

//remove the link with the given socket
struct node* removeU(struct node *head, int socket) {
   struct node **pp = &head;
   while(*pp != NULL) {
      if((*pp)->socket == socket) {
         struct node *dead = *pp;
         *pp = dead->next;
         free(dead);
         break;
      }
      pp = &(*pp)->next;
   }
   return head;
}

void freeUsers(struct node *head) {
   while(head != NULL) {
      struct node *next = head->next;
      free(head);
      head = next;
   }
}

/////////////////////////////////////////////////////////
//                      ROOMS
/////////////////////////////////////////////////////////

struct room* findRoom(struct room *rooms, char *name) {
   while(rooms != NULL) {
      if(strcmp(rooms->name, name) == 0)
         return rooms;
      rooms = rooms->next;
   }
   return NULL;
}

struct room* createRoom(struct room **rooms, char *name) {
   if(name == NULL || name[0] == '\0' || findRoom(*rooms, name) != NULL)
      return NULL;

   struct room *r = (struct room*) malloc(sizeof(struct room));
   if(r == NULL) return NULL;

   strncpy(r->name, name, NAME_LEN - 1);
   r->name[NAME_LEN - 1] = '\0';
   r->members = NULL;

   // append so rooms list in creation order (Lobby first)
   r->next = NULL;
   struct room **pp = rooms;
   while(*pp != NULL) pp = &(*pp)->next;
   *pp = r;
   return r;
}

bool isMember(struct room *r, int socket) {
   return r != NULL && findUBySocket(r->members, socket) != NULL;
}

bool addMember(struct room *r, int socket) {
   if(r == NULL || isMember(r, socket))
      return false;
   struct node *m = (struct node*) malloc(sizeof(struct node));
   if(m == NULL) return false;
   m->socket = socket;
   m->username[0] = '\0';   // names are looked up from the user list
   m->next = r->members;
   r->members = m;
   return true;
}

bool removeMember(struct room *r, int socket) {
   if(r == NULL || !isMember(r, socket))
      return false;
   r->members = removeU(r->members, socket);
   return true;
}

void removeFromAllRooms(struct room *rooms, int socket) {
   while(rooms != NULL) {
      removeMember(rooms, socket);
      rooms = rooms->next;
   }
}

bool shareRoom(struct room *rooms, int a, int b) {
   while(rooms != NULL) {
      if(isMember(rooms, a) && isMember(rooms, b))
         return true;
      rooms = rooms->next;
   }
   return false;
}

int countMembers(struct room *r) {
   int n = 0;
   struct node *m = r ? r->members : NULL;
   while(m != NULL) { n++; m = m->next; }
   return n;
}

void freeRooms(struct room *rooms) {
   while(rooms != NULL) {
      struct room *next = rooms->next;
      freeUsers(rooms->members);
      free(rooms);
      rooms = next;
   }
}

/////////////////////////////////////////////////////////
//                 DIRECT CONNECTIONS
/////////////////////////////////////////////////////////

bool isDM(struct dm *dms, int a, int b) {
   while(dms != NULL) {
      if((dms->a == a && dms->b == b) || (dms->a == b && dms->b == a))
         return true;
      dms = dms->next;
   }
   return false;
}

bool addDM(struct dm **dms, int a, int b) {
   if(a == b || isDM(*dms, a, b))
      return false;
   struct dm *d = (struct dm*) malloc(sizeof(struct dm));
   if(d == NULL) return false;
   d->a = a;
   d->b = b;
   d->next = *dms;
   *dms = d;
   return true;
}

bool removeDM(struct dm **dms, int a, int b) {
   struct dm **pp = dms;
   while(*pp != NULL) {
      struct dm *d = *pp;
      if((d->a == a && d->b == b) || (d->a == b && d->b == a)) {
         *pp = d->next;
         free(d);
         return true;
      }
      pp = &d->next;
   }
   return false;
}

void removeAllDMs(struct dm **dms, int socket) {
   struct dm **pp = dms;
   while(*pp != NULL) {
      struct dm *d = *pp;
      if(d->a == socket || d->b == socket) {
         *pp = d->next;
         free(d);
      } else {
         pp = &d->next;
      }
   }
}

void freeDMs(struct dm *dms) {
   while(dms != NULL) {
      struct dm *next = dms->next;
      free(dms);
      dms = next;
   }
}

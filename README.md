# Multithreaded Chat Server (C)

A multi-user TCP chat server written in C for Linux. Clients connect over TCP sockets, log in with a username, and chat in rooms or through direct messages. Built for the Operating Systems course at Howard University (Fall 2026).

## Features

- One POSIX thread per connected client
- Chat rooms: create, join, and leave rooms (everyone starts in the Lobby)
- Direct messages between two users
- Listing of online users and available rooms
- Readers-writers lock (readers preference) guarding the shared user, room, and DM lists so concurrent clients never corrupt server state
- SIGINT handler for clean shutdown: notifies clients, closes sockets, and frees memory

## Commands

| Command | Description |
| --- | --- |
| `login <username>` | Log in with a username |
| `create <room>` | Create a room |
| `join <room>` | Join a room |
| `leave <room>` | Leave a room |
| `users` | List all users |
| `rooms` | List all rooms |
| `connect <user>` | Open a direct message with a user |
| `disconnect <user>` | Close a direct message |
| `exit` or `logout` | Leave the chat |

## Build and run

```
make
./server
```

The server listens on port 8888. Connect from another terminal with:

```
telnet localhost 8888
```

## Files

- `server.c`: socket setup, accept loop, and shutdown handling
- `server_client.c`: per-client thread, command parsing, and readers-writers synchronization
- `list.c` / `list.h`: linked lists for users, rooms, and direct connections
- `server.h`: shared constants and prototypes

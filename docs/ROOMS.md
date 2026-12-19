# M3 – Lobby
Authenticated commands: ROOM_CREATE mode, ROOM_JOIN id, ROOM_LIST, ROOM_INFO,
ROOM_LEAVE, ROOM_MODE mode, READY, UNREADY, START.
Modes 1/2/3 provisionally allow 6–8 / 8–12 / 10–12 players.
ROOM_LIST returns id:mode:count tokens; ROOM_INFO returns id mode count followed
by username:host:ready tokens. Membership or mode changes reset readiness.
Host is the earliest remaining member. Logout/disconnect removes membership.
16 rooms maximum. START validates host, minimum size and readiness, then returns
ERR GAME_NOT_IMPLEMENTED until M4. No game state is started in M3.

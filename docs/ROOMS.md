# M4.2 - Lobby and game initialization

Authenticated commands: ROOM_CREATE mode, ROOM_JOIN id,
ROOM_LIST, ROOM_INFO, ROOM_LEAVE, ROOM_MODE mode,
READY, UNREADY, START, ROLE, STATE.

Modes:
- 1 wolf: 6-8 players.
- 2 wolves: 8-12 players.
- 3 wolves: 10-12 players.

Maximum 16 rooms.
The host can start the game when all players are ready
and the minimum player count is satisfied.

START assigns secret roles randomly and begins Night 1.
ROLE returns only the requesting player's secret role.
STATE returns public game information without revealing roles.

Joining or changing settings during an active game is forbidden.
Disconnected players remain in the game roster but are marked offline.
Reconnecting to an active match is not implemented yet.

/* Gauntlet's settings for the shared lobby client (lobby.c, lobby.h and stun.h are recomp-online/client, unchanged) */
#define LOBBY_GAME "gdl"
#define LOBBY_DEFAULT "https://recomp-lobby.leonhartz.workers.dev"
#define LOBBY_AGENT "Gauntlet-Native"
const char* online_lobby_url(void);                /* online.c: online.ini [Online] LobbyUrl; test runs only use RECOMP_LOBBY */
#define LOBBY_URL_GAME() online_lobby_url()

#include "pixel/engine.h"

extern const GameDef game_snake,game_blocks,game_pong,game_breakout,game_invaders,game_pac,game_flyer,
    game_jumper,game_tiles,game_mines,game_soko,game_crossing,game_asteroids,game_maze, 
    game_tanks,game_lander,game_artillery,game_vector,game_descent,game_horde,game_dungeon,game_still,game_portals, 
    game_echo,game_abyss,game_blade,game_tether,game_debt,game_signal,game_orbital;

const GameDef *const px_registry[]={ &game_snake,&game_blocks,&game_pong,&game_breakout,&game_invaders,&game_pac,
    &game_flyer,&game_jumper,&game_tiles,&game_mines,&game_soko,&game_crossing,&game_asteroids,&game_maze, 
    &game_tanks,&game_lander,&game_artillery,&game_vector,&game_descent,&game_horde,&game_dungeon,&game_still,&game_portals, 
    &game_echo,&game_abyss,&game_blade,&game_tether,&game_debt,&game_signal,&game_orbital };
const size_t px_registry_count=sizeof px_registry/sizeof px_registry[0];


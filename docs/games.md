# Games and controls

LS and RS are the left and right sticks. L3 and R3 are their clicks. Press R3 from a game's info screen to read its rules. During play, tap SELECT or use Controls in the pause menu to reopen the guide. Move LS to switch between Rules and Controls.

| ID | Game | Controls and objective |
|---|---|---|
| 01 | Snake | LS turns. Eat food, avoid walls and your body, and fill the board. |
| 02 | Falling Blocks | LS shifts and soft drops. RS left/right rotates. L3 holds once per piece. R3 hard drops. Clear rows for points. |
| 03 | Pong | LS Y moves the left paddle. RS Y moves the other paddle in local duel. Choose solo difficulty or duel using LS left/right on the info page. First to seven wins. |
| 04 | Breakout | LS X moves the paddle. R3 serves early. Clear four brick patterns with three balls. |
| 05 | Space Invaders | LS X moves the ship. RS up or R3 fires. L3 activates a rechargeable shield. Clear five waves. |
| 06 | Pac Maze | LS steers. Queue turns before junctions. Power pellets let you eat ghosts. Clear all dots to advance. |
| 07 | Flappy Flyer | R3 or LS up flick flaps. Pass between the pipes and stay on-screen. |
| 08 | Sky Hopper | LS X steers and wraps horizontally. Land on platforms to bounce to 3,000 height. |
| 09 | 2048 | Flick LS in the direction you want to slide. L3 undoes one move and restores its RNG. Reach 2048. |
| 10 | Minesweeper | LS moves the cursor, L3 reveals, and R3 flags. Reveal every safe square. The first reveal protects its neighboring cells. |
| 11 | Sokoban | LS walks and pushes. L3 undoes. Fill all three targets in each of ten rooms. |
| 12 | River Crossing | LS hops. Dodge vehicles, ride logs, and reach four distinct homes per stage. |
| 13 | Asteroids | LS X rotates and LS up thrusts. RS aims and fires. R3 fires forward. L3 boosts with brief protection. Clear five waves in a wrapping arena. |
| 14 | Maze Escape | LS moves. L3 toggles sprint. R3 draws a shortest-path preview and adds five seconds. Escape three seeded mazes that grow from 15 × 7 to 31 × 15. |
| 15 | Bastion Tanks | LS drives. RS aims and fires. L3 boosts. R3 fires a heavy shot through bricks. Defend the base through four waves. |
| 16 | Lunar Lander | LS X rotates and LS up thrusts. L3 stabilizes for fuel. Touch down upright and slow within four marked pads. |
| 17 | Pocket Artillery | LS X angles the barrel, RS Y sets power, L3 chooses a shell, and R3 fires. Choose AI or pass-and-play on the info screen. |
| 18 | Vector Arena | LS moves. RS aims and fires. L3 dashes. R3 spends one of three bombs. Survive 60 seconds. |
| 19 | Deep Descent | LS X steers. RS down or R3 fires while airborne. L3 jumps or confirms an upgrade. Land to refill ammo and descend five sectors. |
| 20 | Horde Survivor | LS moves. Auto-fire targets the nearest foe, with RS override. L3 dashes or picks upgrades. R3 fires a burst. Survive five minutes. |
| 21 | Raycast Dungeon | LS up/down walks and LS X strafes. RS X turns. L3 interacts. R3 shoots. Find the key, open the door, and reach the exit. |
| 22 | Stilltime | LS moves. RS aims and fires. L3 dodges. R3 toggles flick fire. Idle time runs at 5% speed. Clear five rooms. |
| 23 | Portal Link | LS walks and pushes. RS latches aim. L3 places A and R3 places B on sockets. Portals emerge along the exit socket's normal. Push crates onto plates and cross arrow tiles in the indicated direction. |
| 24 | ECHO | LS moves. RS aims and fires. L3 dashes. R3 spends energy to delete the oldest echo. Your last ten seconds become a looping echo whose shots can hit you. Survive one minute. |
| 25 | ABYSS | LS moves and RS latches a flashlight. L3 sends a sonar pulse that alerts creatures. R3 fires along the last aim. Bring three artifacts back to the starting airlock. |
| 26 | BLADE | LS X moves. Flick RS toward the boss to slash. L3 dodges. R3 parries `!` strikes. Dodge `X` strikes. Break posture and slash to finish. |
| 27 | TETHER | LS drives A and RS drives B. L3/R3 anchor their respective bodies. Use the two switches or cross the marked switch with the cable, then bring both bodies to the marked exits. |
| 28 | TIME DEBT | LS moves. RS aims and fires. L3 toggles freeze. R3 rewinds up to two seconds of position and velocity. Debt is repaid at 2× world speed. Survive 90 seconds. |
| 29 | SIGNAL LOST | LS moves. RS aims and fires. L3 takes cargo or extracts. R3 dashes. In the dock upgrade menu, LS selects, L3 buys, and R3 deploys. Bank cargo at the airlock to advance. |
| 30 | ORBITAL | LS thrusts. RS aims and fires. L3 boosts. R3 fires along the last aim. Use the planets' gravity to clear five waves. Fly over plus signs to collect fuel. Ships bounce at arena bounds and shots expire there. |

Falling Blocks tries the original rotation position, one cell left and right, two cells left and right, and then one cell up. Each piece has a lock delay and a bounded number of lock resets.

TETHER uses one straight spring-damper cable. The cable passes across walls while the bodies collide with walls. Sustained strain breaks the cable after 18 simulation ticks. Early rooms can be solved with one stick at a time. Later rooms benefit from alternating movement, anchoring, or using both sticks. When a room says ANCHOR AND PULL, anchor one body and stretch the cable across the switch.


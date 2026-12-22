# FKZ API Commands

| Chat                  | Console          | Default flag | Description                                         |
| --------------------- | ---------------- | ------------ | --------------------------------------------------- |
| `!crosschat`          | -                | open         | Choose what you see of cross-server chat, in a menu |
| `!crosschat <on/off>` | -                | open         | Show or hide cross-server chat for yourself         |
| -                     | `mm_fkz_reload`  | console only | Reload `core.cfg` without a map change              |
| -                     | `mm_fkz_version` | console only | Print the plugin and interface versions             |

The `!crosschat` menu needs [mm-cs2menus](https://github.com/FemboyKZ/mm-cs2menus), without it the command switches cross-server chat on and off.
In it a player hides all messages, those of one game, or those of single players, picked from a list of who is on each server.
The choices are saved in the `Database` of `core.cfg`; without one they last until the player leaves.

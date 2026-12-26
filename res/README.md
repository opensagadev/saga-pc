# Game files

Put your own copy of the GOG PC release of *LEGO Star Wars: The Complete Saga* here. Git ignores everything in this
folder except this page. Links to the files work too.

To compare functions (`make diff`, `make match`, `make proof`), only the executable is needed:

| File | Bytes | SHA-256 |
|---|---:|---|
| `res/orig/LEGOStarWarsSaga.exe` | 5,111,808 | `239f6c09b73e5764ced7469f158b621ff34c9984b5b0a850fe77248add259113` |

To run the game (`make run`), copy these from the installation folder as well:

| File | Bytes | SHA-256 |
|---|---:|---|
| `res/binkw32.dll` | 167,936 | `feeb17a6f9a8287061fe350c08ff017d8d92bec46773448101ef1e771c9a0118` |
| `res/GAME.DAT` | 654,816,452 | `5386219cb138d7ecb61e6d6d0ba171e03419e14609680a8f8b93717ef35e8a89` |
| `res/EPISODE_I.DAT` | 1,074,185,276 | `40a05a59fc89e41622158888a0bf691a6acfa843730b8f3e8c3624174b386620` |
| `res/EPISODE_II.DAT` | 476,885,976 | `ea876b05c5069cd98a9c521c57a416cc0378f96ac585d208df983685d3769298` |
| `res/EPISODE_III.DAT` | 322,700,432 | `84b2951c9367df25ed2cbb25d028557c626f9cf14707278ea80b5ac148ac5f0c` |
| `res/EPISODE_IV.DAT` | 642,978,696 | `9934aea7a7ab9de08eb2b850c3e074bdbf07f5be30ab048a00b696b8216777ca` |
| `res/EPISODE_V.DAT` | 444,830,180 | `edee7a4563169e36503691b5af8062ed35b530192d03af47309c0b90c8bfd21c` |
| `res/EPISODE_VI.DAT` | 662,033,440 | `7554b22b249cac4809dd0512572cd032255c9532167ee0e2794717ec337aba5a` |
| `res/Audio/`, `res/Movies/` | 311 files | `1e50a339f0285dc8e6a68da08a332e35a96d024e691281e464cd4aa650b727ae` (see below) |

The hash of the two folders is the hash of their hash list:

```sh
cd res && find Audio Movies -type f | LC_ALL=C sort | xargs -d '\n' sha256sum | sha256sum
```

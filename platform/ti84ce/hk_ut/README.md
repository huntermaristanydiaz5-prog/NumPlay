# TI-84 Plus CE asset paging prototype

These are development tools. There is no playable program here. Do not transfer the AppVars alone.

From the repository root run

```sh
python platform/ti84ce/hk_ut/verify.py games/undertale/src/data.bin games/hollowknight/src/data.bin
python platform/ti84ce/hk_ut/pack_ce.py games/undertale/src/data.bin build/ut
python platform/ti84ce/hk_ut/pack_ce.py games/hollowknight/src/data.bin build/hk
```

Use a fresh output directory per build. The packer can also scan for an uncompressed UTD1 or HKNW table in an NWA. It does not translate ARM instructions. Only the repository data files and synthetic wrappers have been tested locally.

| Game | Prefix | Data bytes | Archived variables |
|---|---|---:|---:|
| Undertale | UT | 1406620 | 24 |
| Hollow Knight | HK | 1768916 | 30 |

The 60000-byte pages preserve all logical offsets. Pass the prefix and actual byte count to ce_mount, then use ce_read with a logical byte offset. Remount after archive changes. The reader checks page sizes and magic only. Use matching, trusted data sets.

Remaining work includes replacing direct section pointer arithmetic in both engines, streaming compressed blocks across page boundaries, fitting code and working memory within CE limits, and testing on a CE. The diagnostic workflow does not produce installable builds.

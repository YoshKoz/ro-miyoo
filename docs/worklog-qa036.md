# Candidate review for the Yoshi-01 follow-up

Tested together on main `aee5021`: [Windows save #105](https://github.com/YoshKoz/ro-miyoo/pull/105) at `041195e07b710f0ccd9bd3bb1c145ba57c854827` and [Basic Info HUD #106](https://github.com/YoshKoz/ro-miyoo/pull/106) at `d0840fcb6c8a727a3aeb46f4a2afac2f7a42ff53`. The candidate tree is `2108fc0ccfacf6ce06d88b13280b0902f60241f3`. Main already includes the camera/decor fix from #107.

- Save review: #105 uses Windows replacement semantics and covers repeated saves and a failed temp write. The Windows-targeted headless suite passed under Wine. Native Windows validation is pending.
- HUD review: #106 introduces Basic Info, shortcut and chat displays and moves zeny into the shop footer. Check readability on the Miyoo before closing device acceptance.
- Device #b48be28: the shipped assets contain only the base male Novice body and head. Both preview and world rendering fall back to those sprites when the selected palette asset is absent. This accounts for the visible colour selectors doing nothing in this build. Record any hairstyle issue independently when actual alternate styles are staged.
- Device #b48be28: the package contains item icon `512.png`. The reported brown ground drop still needs a screenshot comparison with the actual icon, ground sprite and renderer fallback. The existence of an inventory icon alone cannot establish which image was drawn.
- Resume position, short-step movement and Bash feedback remain device observations. Check restore coordinates under a controlled exit and the event-to-render path for damage numbers and Bash before changing save or combat rules.

## Candidate checks

- Clang headless suite, strict GCC host integration including synthetic screenshot fixtures, UI (32/32), and shop routes passed.
- Cortex-A7 QEMU passed 545 checks across five suites. The full ARM game smoke test was skipped because the Miyoo SDL cross-build was unavailable.
- Content suite passed 191/199 checks with the b48be28 asset package. The eight failures are missing BGM files (05, 09, 10 and 26), also observed with the device build's content check.
- The host UI suite restored the exact save position after restart. Recheck the physical-device exit and relaunch sequence with the same slot before treating the reported spawn reset as resolved.

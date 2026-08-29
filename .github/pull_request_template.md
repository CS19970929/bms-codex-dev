## Change summary

- What changed:
- Why:
- Components: [ ] APP  [ ] IAP  [ ] PC tool  [ ] shared/quality

## Safety impact

- [ ] No protection/MOS behavior changed
- [ ] No boot/IAP/Flash layout behavior changed
- [ ] No watchdog/interrupt behavior changed
- [ ] No communication parser/protocol behavior changed

If any item above is false, describe the failure mode, fail-safe behavior and tests:

## Verification

- [ ] `python tools/bms.py check --base origin/master`
- [ ] O0 host tests pass
- [ ] O2 host tests pass
- [ ] O0/O2 outputs match
- [ ] ASan/UBSan pass
- [ ] Cppcheck pass for changed firmware code
- [ ] Critical changes include/update tests
- [ ] PC Release build checked when PC code changed
- [ ] Keil O2 production build checked when firmware release is intended
- [ ] HIL/target-board regression completed when firmware release is intended

## AI-generated changes

If AI was used:

- Agent/tool:
- Checks actually run by the agent:
- Checks not run and reason:
- Any warning/test/suppression/config change made to satisfy CI: none / describe

## Release notes

- Compatibility/protocol impact:
- Parameter/Flash migration impact:
- Upgrade/rollback impact:

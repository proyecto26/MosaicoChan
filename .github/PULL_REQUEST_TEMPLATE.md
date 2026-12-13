issue: #<number>   <!-- or "closes #<number>" when merging should close it -->
design: <link>   <!-- only if there's UI -->
flag: `<FEATURE_FLAG>`   <!-- only if it's behind a flag or permission -->

## Description

<One plain first-person sentence per real change: what changed and what the user sees.>

<Optional: one more sentence only for what the diff doesn't show
(deploy order, a known limitation, a decision the reviewer needs to make).>

## Type

- [ ] Bug fix (#<issue>)
- [ ] New functionality
- [ ] Updated functionality
- [ ] Cleanup / Security

## Testing

- [ ] Manual (please describe)
- [ ] Unit
- [ ] None

<Only what the diff doesn't show: commands in order (dry run first), the scope of each run,
operator notes. For backfills and migrations, the exact commands.>

## Screenshots and video

<Required when there's a UI or layout change. Otherwise "None, no UI change.">

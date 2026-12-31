# Agent notes

## Shell commands: do not use `$PWD`

Use literal absolute paths in commands, for example
`/path/to/mightyno9-vita/build/...` (substitute your actual checkout path).
Do not use `$PWD`.

The agent's file-access checker reads command text before the shell expands it
and can treat `$PWD` as empty. For example, `"$PWD/build/..."` can be checked as
`//build/...`, producing a false "excluded by organization content policy"
denial for an unintended root-level path.

This project uses `build/` for build output and exported assets, and
`screenshots/` and `automated-tests/` for local captures and test output.
Gitignored status alone does not mean a file is restricted.

If an access denial shows a path beginning with `//` or otherwise not matching
the intended location, check the command text for unexpanded shell variables.
Use literal absolute paths from the outset to avoid this ambiguity. Respect
content-policy denials: do not retry denied files through alternative tools or
commands.

Please use screen/video captures as a last resort and try to base your judgement mostly on the original game data.

For quick verification, please use the mac-clone. It is mostly identical to the Vita version.

When asked for checking something, analyze first and present your findings before changing the code. This is valid unless the user explicitly asks for a change.

Do not create new build folders for testing out changes, just use the regular mac-clone build.

Use GMT+1 (Europe/Berlin) for the timestamp version of the game, not UTC.

# systems

A systems roadmap covering Unix, OS & kernels, networking, distributed systems, performance, computer architecture, languages/runtimes, and databases.

Heavily based on the [Open Systems Engineering Roadmap (OSER)](https://github.com/sampsn/oser/). See [PROGRESS.md](PROGRESS.md) for the full numbered checklist.

## Layout

- `roadmap/`: standalone, Linux-specific exercise briefs (requirements, edge cases, build notes, and references)
- `PROGRESS.md`: track-by-track checklist linking to each project brief
- `solutions/`: implementations

## Follow Along

To work through the roadmap yourself with a clean slate, remove `solutions/` (`rm -rf solutions/`) and follow [PROGRESS.md](PROGRESS.md) and `roadmap/`.

Default C build flags:

```sh
cc -std=c17 -Wall -Wextra -Werror -g -O0 <source.c> -o build/<binary>
```

Add `-fsanitize=address,undefined` during development for memory, leak, and undefined-behavior checks.

## Credits & License

The roadmap structure and adapted briefs in `roadmap/` and [PROGRESS.md](PROGRESS.md) are based on the [Open Systems Engineering Roadmap (OSER)](https://github.com/sampsn/oser/) by Gabriel Sampson and OSER contributors, licensed under [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/).

Original code, Makefiles, and tests in this repository are licensed under the [MIT License](LICENSE).

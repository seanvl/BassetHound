# Contributing to Basset Hound

Thank you for helping. Bug reports, ideas and code are all welcome.

## Report a bug or suggest something

[Open an issue](https://github.com/seanvl/bassethound/issues). For a bug, say what
you did, what you expected and what happened, and which system you use. Issues are
public, so don't attach your own records. A few made-up lines that show the same
problem are better.

## Change the code

1. Read [ARCHITECTURE.md](ARCHITECTURE.md) to find the right place, and the
   [rules for the code](BUILDING.md#rules-for-the-code).
2. For anything larger than a fix, open an issue first, so that nobody does work that
   doesn't fit.
3. Make a branch, and change one thing at a time.
4. Add a test that fails without your change. Reading, saving and calculating are
   tested in `src/engine/tests`, and what the screens do in `tests`.
5. Run `make test`.
6. Open a pull request that says what changes for the person using the app. GitHub
   builds and tests it on Linux, Mac, iPhone and iPad.

## What matters most

- **Never lose anyone's data.** A new version has to open what every earlier version
  saved. If your change touches what is saved, say so in the pull request.
- **Keep it simple to use.** Logging and comparing should be easy for someone who has
  never used the app.
- **Say what is wrong and how to fix it.** An error message that only says that
  something failed is not enough.

## Style

Follow the code around your change. Lines are up to about 110 characters, and
indents are four spaces. A comment says why something is done, or what a caller has
to know, and not what the next line does.

## License

Basset Hound is under the [Mozilla Public License 2.0](LICENSE), and what you
contribute will be too. Start each new source file with the same license notice as
the others.

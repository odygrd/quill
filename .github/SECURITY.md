# Security Policy

Report a security issue privately through a
[security advisory](https://github.com/odygrd/quill/security/advisories/new), not a public issue.

A security issue is one that untrusted data can trigger while the application uses Quill correctly, such as a string
whose content makes the backend read or write out of bounds, or text that changes the structure of a JSON or logfmt
record. Plain-text output is different: with the default `BackendOptions::check_printable_char`, the backend writes
`\n`, `\r`, `\t` and the bytes from 0x80, e.g. UTF-8, as they are, and the other control characters, such as ESC, DEL
and U+0080 to U+009F, as hex, so an argument with a line break makes a record span several lines and invalid UTF-8
reaches the output. That is expected, not a vulnerability, and so is anything that a `check_printable_char` set by the
application lets through.

Incorrect use is not a Quill vulnerability, for example a `char const*` argument without a terminating null character,
or a `StringRef` to a string that was destroyed. Neither is what an application chooses to log, such as passwords.

Fixes go into the next release. Quill is header-only, so applications get a fix by updating Quill and rebuilding.
Quill is maintained on a reasonable-effort basis: please allow 90 days for a fix before disclosing an issue publicly.

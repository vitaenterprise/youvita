# Security policy

Please **do not open a public issue** for a vulnerability. Report it through
[GitHub security advisories](https://github.com/vitaentrerprise/youvita/security/advisories/new): what is affected, how to reproduce it and the impact.

**In scope:** the app, the plugin sandbox (`src/guion.*`, `src/guiones.*`), the released VPKs and the CI workflows.
**Out of scope:** YouTube, HENkaku, Ensō, VitaShell and third-party plugins.

Install YouVita only from [Releases](https://github.com/vitaentrerprise/youvita/releases), a store that links to them, or your own build. Every release lists the
SHA-256 of its VPK: compare it with `sha256sum youvita-*.vpk`.

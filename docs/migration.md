# Historical migration notes

This describes the original extraction, before the independent compiler API.


This draft is based on the extracted LBX implementation as inspected on 2026-12-23. It is not a claim that the current compiler implements every requirement. In particular:

| Area | Existing implementation | Proposed independent core |
| --- | --- | --- |
| Factory calls and named props | Implemented, with special cases | Retain generic C++ lowering |
| C++ expression scanning | Lexical scanner | Retain restricted boundaries |
| Fragment lowering | Hard-coded Ladybyte `Fragment` | Unqualified customization call or profile selection |
| Built-in widgets and text | Hard-coded generator behavior | Move into Ladybyte profile |
| Event and binding prefixes | Fixed supported list | Profile-specific syntax |
| `@style` declarations | Hard-coded parser and generator support | Ladybyte extension |
| Explicit `props` | Special-cased in generator | Enforce mutual exclusion and expression form |
| Diagnostics and source positions | Byte ranges and `#line` support | Retain; add precise source maps for tools |
| Independent C++ namespace / CMake package | Legacy `ladybyte::lbx` and `LadybyteLbx` naming | Consider separate API and package migration |
| UTF-8 / identifier handling | Byte scanner; no full encoding validation established | Explicit portable encoding contract |

Migration should preserve the existing Ladybyte integration through regression tests while adding independent core conformance tests. The compiler's namespace, package naming and profile-registration API are deliberately not fixed by this language document.

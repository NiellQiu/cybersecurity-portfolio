# Designer Retail Security Lab

A C++17 and MySQL retail-management system presented as a transparent security-engineering case study.

> **Project status:** Educational portfolio project. Security hardening and build reproducibility are in progress. Do not use this code with real credentials, customer data or production systems.

## Why this project is here

This system began as a university Workshop 1 project. I later revisited the completed application as a post-assignment security review: inspect the existing design, identify security risks, separate evidence from unsupported claims, restore reproducible build metadata and define concrete remediation priorities.

This curated portfolio copy is a narrowly sanitized derivative of the reviewed snapshot. It removes distributed credential hints, replaces root/blank database defaults and uses disabled, obviously synthetic fixture identities. The exact historical snapshot is retained unchanged in a private archive. These presentation safeguards reduce exposure in this portfolio edition but are not presented as complete authentication remediation.

## System capabilities

- authentication, account lockout, session timeout and activity logging
- role-aware menus for Superadmin, Admin, Store Manager and Sales Associate users
- customer, inventory, product, coupon and sales workflows
- MySQL access through MySQL Connector/C++
- statistical forecasting with moving averages, exponential smoothing and linear regression
- CSV/TXT reporting, with optional Cairo-backed PDF export

## Security review at a glance

| Area | Evidence in the reviewed source | Priority |
| --- | --- | --- |
| Password storage | Passwords are hashed with raw, unsalted SHA-256 through OpenSSL | P0: replace with a password-specific KDF such as Argon2id |
| Password-reset authorization | Store Manager is accepted by a reset-password role check despite an admin-only message | P0: define and enforce one authorization policy |
| Bootstrap accounts | The historical snapshot distributed a shared credential; the public fixture disables every seeded account | P0 remains open: implement tested first-run provisioning or runtime-supplied values |
| Query handling | Prepared statements are present in reviewed authentication flows | P1: audit every database call and add negative tests |
| Security assurance | No executable automated security test suite is present | P1: add repeatable unit, integration and abuse-case tests |
| Build reproducibility | VS2019 project/filter files and dependency templates are present | P1: verify with genuine MSVC v142 and vendor binaries |

Read the evidence and limitations in the [security review](docs/security-review.md) and [threat model](docs/threat-model.md).

## Architecture

```mermaid
flowchart TD
    UI["Console UI and menu handlers"] --> M["Domain managers"]
    M --> DB["Database wrapper"]
    DB --> SQL[(MySQL)]
    M --> LOG["Activity logging"]
    M --> STATS["Statistical analytics"]
```

The [architecture notes](docs/architecture.md) map these components to the reviewed source and identify the main trust boundaries.

## Curated repository guide

| Path | Purpose |
| --- | --- |
| [`src/`](src/) | All 18 C++ implementation files |
| [`include/`](include/) | All 18 project headers |
| `Workshop1_Danil.sln` / `.vcxproj` / `.filters` | Visual Studio 2019 x64 Debug/Release build metadata |
| [`BUILDING_VS2019.md`](BUILDING_VS2019.md) | Clean-machine dependency and build instructions |
| [`Local.Build.props.example`](Local.Build.props.example) | Placeholder-only local dependency paths |
| [`config.ini.example`](config.ini.example) | Safer local database configuration template |
| [`database/`](database/README.md) | Sanitized synthetic fixture and its safety constraints |
| [`docs/`](docs/architecture.md) | Architecture, threat model and source-review evidence |
| [`SECURITY.md`](SECURITY.md) | Responsible disclosure guidance and project scope |

Historical academic design files, duplicated test reports, fix logs and unsupported “production-ready” claims were deliberately excluded from this portfolio copy. They remain in the immutable source snapshot and private archive for provenance.

## Build status

The project includes a Visual Studio 2019 **v142**, **C++17**, **x64** configuration for Debug and Release. MySQL Connector/C++ and OpenSSL paths are supplied through an ignored `Local.Build.props`; Cairo-backed PDF export is optional and disabled when its headers are unavailable.

Prior isolated validation covered all 18 translation units with Oracle MySQL Connector/C++ 8.0.33 headers, normal and Windows-only preprocessor paths, native linking through test doubles, and bounded startup/exit smoke checks. This is useful build evidence, but it is **not** a substitute for a genuine Visual Studio 2019 build with the actual x64 libraries or a live MySQL integration test. Follow the [VS2019 build guide](BUILDING_VS2019.md) for that environment-specific check.

## Local lab warning

The file [`database/sanitized-demo-setup.sql`](database/sanitized-demo-setup.sql) retains the schema, products, transactions and report data needed for study while replacing customer-style contacts and disabling all seeded users. It drops and recreates its database. Read the [database safety notes](database/README.md) before importing it, use only a disposable local environment and provision any local login separately.

## Hardening roadmap

1. Record a clean Visual Studio 2019 build with the real x64 dependencies.
2. Replace raw SHA-256 password storage and migrate legacy hashes safely.
3. Remove shared bootstrap credentials and require secure first-run provisioning.
4. Correct password-reset authorization and test every role boundary.
5. Add automated authentication, authorization, input-validation and database tests.
6. Audit every database query and generated file path.
7. Reassess each finding and link it to reproducible closure evidence.

## Provenance

Curated from the security-review snapshot `NiellQiu/Workshop1_Advance@08e4e8bdfd384cde8d944fba9ad1cf963143c16b`. The exact snapshot is retained in the private archive; this public edition contains the narrowly documented safety substitutions above. This post-assignment presentation does not represent the original university submission state and makes no claim of production security.

## Responsible use

Use synthetic data only. For reporting a new concern, follow [SECURITY.md](SECURITY.md).

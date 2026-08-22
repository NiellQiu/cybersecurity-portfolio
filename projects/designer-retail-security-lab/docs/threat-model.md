# Threat Model

## Purpose and scope

This is a lightweight threat model for the local console application, its configuration files, generated files and MySQL database. It is based on static source inspection; runtime behaviour has not yet been verified.

## Assets

- user credentials and role assignments
- customer contact and purchase information
- product, inventory, sales and coupon records
- activity logs, receipts, reports and backups
- database credentials and local configuration
- integrity of administrative actions

## Assumptions

- The program runs on a Windows workstation and connects to MySQL.
- Multiple application roles may use the same installation.
- Local files and the database could be copied by someone with host access.
- The reviewed repository does not demonstrate a hardened deployment environment.

## Priority misuse cases

| Misuse case | Existing control observed | Gap to address |
| --- | --- | --- |
| Offline cracking of copied password hashes | Password values are hashed | Raw unsalted SHA-256 is fast and unsuitable for password storage |
| Login using shared bootstrap credentials | Public fixture users are disabled and contain no reusable credential | The historical snapshot distributed a shared value, and secure first-run provisioning is still missing |
| Lower-privilege user resets another account | A role check exists | Store Manager is included despite the admin-only policy message |
| SQL injection through unreviewed input | Prepared statements appear in reviewed authentication paths | A repository-wide query audit and negative tests are still required |
| Credential leakage from configuration | `config.ini` is ignored; public example/source defaults use a dedicated placeholder | Local secrets still require safe provisioning; history must be checked separately |
| Sensitive data written to files or logs | Dedicated logging/reporting components exist | Data minimisation, permissions and retention are not documented or tested |
| Malicious or outdated native dependency | Dependencies are named in setup material | Versions, integrity verification and update policy are incomplete |
| False confidence from documentation | Multiple manual reports exist | Claims need reproducible commands and artifacts rather than percentages alone |

## Security objectives

1. Only an authenticated, explicitly authorised role can perform each sensitive action.
2. A database leak should not make password recovery inexpensive.
3. No real secret or personal dataset should be committed or included in examples.
4. Database queries should remain safe for malformed and adversarial input.
5. Security claims should be traceable to repeatable tests or review evidence.

## Validation plan

- create a role/action matrix and test every denied transition
- add password migration and verification tests before changing stored hashes
- test malformed, boundary-length and encoded input across database operations
- inspect all dynamic SQL construction and file-output paths
- run secret scanning over the full Git history
- reproduce the build from a clean Windows environment before enabling CI

# Security Policy

## Project status

This repository is an educational security-review project, not a supported production product. No released version is currently designated as secure for real credentials or customer data.

## Reporting a concern

If GitHub private vulnerability reporting is available for this repository, use **Security → Report a vulnerability**. Otherwise, open a minimal issue requesting a private contact channel and do not include exploit details, credentials, personal data or other sensitive material in the public issue.

## In scope

Useful reports include:

- authentication or authorization bypasses
- credential, configuration or personal-data exposure
- SQL injection or unsafe query construction
- privilege escalation between application roles
- insecure dependency loading or build instructions
- incorrect security claims in documentation

## Known limitations

The current review already records raw SHA-256 password storage, historically distributed shared credentials, a missing secure-provisioning flow, a password-reset role mismatch and missing executable security tests. The public edition removes the credential hints and disables seeded accounts, but those distribution safeguards do not close the authentication design findings. Review [docs/security-review.md](docs/security-review.md) before reporting one of these known items.

## Disclosure expectations

There is no guaranteed response or remediation time for this educational project. Please allow a reasonable opportunity to investigate before publishing a new issue in detail.

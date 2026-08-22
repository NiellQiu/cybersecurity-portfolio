# Cybersecurity Portfolio

Practical secure-code review, threat modelling and build-assurance work applied to an educational C++ system.

## Featured case study

### Designer Retail Security Lab

*Designer Retail Management System (Workshop 1 C++ Project — Security Review and Portfolio Edition)*

A C++17 and MySQL console application covering authentication, role-aware user management, customers, inventory, sales, reporting and statistical forecasting. I revisited the completed Workshop 1 project as a post-assignment security-engineering case study instead of presenting it as production-ready software.

[Explore the project](projects/designer-retail-security-lab/README.md) · [Browse the C++ source](projects/designer-retail-security-lab/src/) · [Read the security review](projects/designer-retail-security-lab/docs/security-review.md) · [Open the threat model](projects/designer-retail-security-lab/docs/threat-model.md) · [Follow the VS2019 build guide](projects/designer-retail-security-lab/BUILDING_VS2019.md)

#### Security-review scope

- Password-storage design and the risks of raw, unsalted SHA-256
- Password-reset authorization and role-policy inconsistencies
- Historical shared bootstrap credentials and the remaining provisioning gap
- Prepared-statement use in reviewed authentication and user-management paths
- Trust boundaries between the console UI, domain managers, database wrapper and MySQL
- Gaps between legacy security claims and repeatable assurance evidence

#### Engineering evidence

- Restored Visual Studio 2019 `v142`, C++17 and x64 project/filter manifests
- Isolated machine-local MySQL Connector/C++ and OpenSSL paths in an ignored properties file
- Verified 18 source translation units and 18 headers are represented exactly once
- Performed 72 isolated syntax checks across normal and Windows-only preprocessing paths
- Completed four isolated compile, link and startup-smoke configurations with test doubles
- Documented limitations and remediation priorities instead of claiming production security

#### Key findings

| Priority | Finding | Recommended direction |
| --- | --- | --- |
| P0 | Raw, unsalted SHA-256 is unsuitable for password storage | Replace it with a password-specific KDF such as Argon2id |
| P0 | Password-reset role checks and the displayed policy are inconsistent | Define one authorization policy and add negative tests |
| P0 | Historical snapshot distributed shared credentials; secure provisioning remains open | Implement tested first-run provisioning or runtime-supplied values |
| P1 | Security behaviour lacks executable abuse-case coverage | Add unit, integration and negative authorization tests |
| P1 | Build validation has not used genuine MSVC and vendor runtime DLLs | Rebuild on Windows with Visual Studio 2019 and a live test database |

#### Status and limitations

This is an educational security-review case study, not a production-ready retail platform. The public portfolio edition replaces credential hints and customer-style fixture contacts with a disabled, obviously synthetic dataset; the exact historical snapshot is retained unchanged in a private archive. This distribution safeguard does not close the underlying authentication findings. The isolated validation supports source coverage and build-manifest consistency, but genuine MSVC compilation, vendor-library linking, live-MySQL behaviour and the documented security remediations remain future work.

#### Skills demonstrated

`C++17` · `Secure code review` · `Threat modelling` · `Authentication review` · `MySQL` · `Visual Studio build engineering` · `Technical documentation`

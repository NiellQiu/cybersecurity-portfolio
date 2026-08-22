# Sanitized Database Lab Fixture

`sanitized-demo-setup.sql` retains the Workshop schema, products, transactions and report data in a presentation-safe public form. All identities are deliberately synthetic: customer names are numbered, addresses use the reserved `example.invalid` domain, phone values are `NULL`, and seeded accounts are disabled with a non-reusable marker instead of a credential hash.

## Read before importing

- The script begins with `DROP DATABASE IF EXISTS designer_retail_db`; it destroys any database with that name.
- It creates synthetic products, customers, sales and disabled demonstration accounts.
- The seeded accounts are disabled and cannot be used to log in.
- The original shared-login design remains a historical P0 security finding; public sanitization does not implement or replace secure account provisioning.
- Use it only in a disposable local MySQL instance with no real credentials or customer data.
- Review the entire script before execution. Do not run it against a shared, school, company or production server.

## Safer local database account

Run the fixture with a local database-administration account, then create a separate database application account with a unique local password. For example, adapt and execute the following as an administrator:

```sql
CREATE USER 'designer_retail_app'@'localhost'
    IDENTIFIED BY '<unique-local-password>';
GRANT SELECT, INSERT, UPDATE, DELETE
    ON designer_retail_db.*
    TO 'designer_retail_app'@'localhost';
FLUSH PRIVILEGES;
```

Copy `../config.ini.example` to the ignored `../config.ini`, replace its password placeholder with the same unique local value, and never commit that file.

The SQL fixture intentionally does not create an active application user. If you need to exercise authenticated application flows, provision a temporary local account separately, use a unique value that is never committed, and remove the account after testing.

## Known limitation

The public portfolio source removes the historical shared-login hint, but it does not yet implement secure first-run administrator provisioning. The planned remediation is tested provisioning plus a password-specific KDF. The exact historical fixture and source are retained unchanged in a private archive for provenance.

See the [security review](../docs/security-review.md) for the complete finding and closure criteria.

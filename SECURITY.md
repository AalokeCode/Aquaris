# Security policy

## Supported versions

Security fixes are applied to the latest code on the `main` branch. The project does not currently maintain older release branches.

## Reporting a vulnerability

Do not open a public issue for a vulnerability. Use the repository's **Security → Report a vulnerability** workflow to submit a private GitHub security advisory.

Include:

- A concise description and likely impact
- Affected commit or release
- Reproduction steps or proof of concept
- Any suggested mitigation

Please avoid accessing devices or networks you do not own. Maintainers will acknowledge a valid report when available and coordinate disclosure after a fix exists.

## Deployment boundary

Aquaris is designed for a trusted local network. It uses HTTP Basic authentication over plain HTTP because TLS is not practical for this constrained local interface. Therefore:

- Never expose or port-forward the device to the public internet.
- Use a unique admin password of at least eight characters.
- Treat anyone on the same Wi-Fi network as potentially able to observe unencrypted traffic.
- Keep the setup access point active only while provisioning.
- Install firmware only from a trusted build or release.

For remote access, use a separately secured gateway or a purpose-built IoT platform. Do not weaken the local API authentication.

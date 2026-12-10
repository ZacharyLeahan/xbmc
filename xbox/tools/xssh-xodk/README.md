# Native ngrok transport for Xbox MCP

The Xbox opens an SSH connection to ngrok and serves MCP at the HTTPS domain assigned to the account. Kodi must be running. Redux can remain the boot dashboard.

## Build

Check out the pinned NXDK fork for its libssh2 and Mbed TLS source trees, Xbox configuration and Makefile. Pass that checkout as `--xssh`. [Pinned XSSH source](https://github.com/ZacharyLeahan/xbox-ssh-client-nxdk/tree/e0717c3197c38abae6c6adead82b6d2d3e94569f) � [Original client by jws325](https://github.com/jws325/Xbox-ssh-client) Run the following with the XODK clang and LLVM tools on PATH.

```text
python build.py --xssh PATH_TO_XSSH --sdk PATH_TO_XODK_SDK --source PATH_TO_XODK_SOURCE --output PATH_TO_LIBRARY
```

Configure the Kodi application with `-DKODI_XBOX_XSSH_PREFIX=PATH_TO_LIBRARY`. Install its matching Xbox settings XML and English language strings with the XBE.

## Pair a console

1. Register the public half of a dedicated RSA SSH identity in the ngrok dashboard under **Settings → SSH Public Keys**. Keep the private half on the provisioning computer.
2. In Kodi, enable its web server and MCP. Under **Services → Control**, enter the assigned ngrok domain without a scheme or path and a random MCP bearer token of at least 32 characters. Enable public MCP.
3. On its first connection Kodi generates a device key in the XBE directory. Copy `ngrok-device.pub` to the provisioning computer. Keep `ngrok-device.bin` on the console.
4. With Python's `cryptography` package installed, run `python provision.py --device-public-key ngrok-device.pub --identity PATH_TO_RSA_PEM --output OUTPUT_DIRECTORY`. Supply a dedicated RSA private key in PEM format. Copy the resulting `ngrok-peer.pub` and encrypted `ngrok-identity.pem` into the XBE directory. Kodi retries the connection automatically.
5. Configure a Streamable HTTP MCP client with `https://YOUR_DOMAIN/mcp` and the header `Authorization: Bearer YOUR_MCP_TOKEN`. The token and SSH identity serve different purposes. Treat access to Kodi's profile and the console filesystem as privileged.

The transport pins the US regional SSH endpoint's host key. A changed pin requires independent verification before updating the build. Turning off public MCP closes the SSH connection.

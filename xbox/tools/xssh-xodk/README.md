# Native ngrok transport for Xbox MCP

The Xbox opens an SSH connection to ngrok and serves MCP at the HTTPS domain assigned to the account. Kodi must be running.

## Build

Check out the pinned NXDK fork for its libssh2 and Mbed TLS source trees, Xbox configuration and Makefile. Pass that checkout as `--xssh`. [Pinned XSSH source](https://github.com/ZacharyLeahan/xbox-ssh-client-nxdk/tree/e0717c3197c38abae6c6adead82b6d2d3e94569f) · [Original client by jws325](https://github.com/jws325/Xbox-ssh-client) Run the following with the XODK clang and LLVM tools on PATH.

```text
python build.py --xssh PATH_TO_XSSH --sdk PATH_TO_XODK_SDK --source PATH_TO_XODK_SOURCE --output PATH_TO_LIBRARY
```

Configure the Kodi application with `-DKODI_XBOX_XSSH_PREFIX=PATH_TO_LIBRARY`. Install the matching settings XML, Estuary skin and English language strings with the XBE. The installation directory must be writable so Kodi can save its private key.

## Pair a phone

Use this when an agent needs to reach Kodi from outside your home. For a client on the same network, use the LAN MCP address in Services → Control.

1. Open **Settings → Services → Remote access → Pair a phone**. If prompted, enable the Kodi web server for your home network. Note the TV code, close the dialog and scan the QR code on a phone connected to your trusted home Wi-Fi. You can also type the displayed URL.
2. Enter the code on the phone. Kodi prepares an SSH identity on the Xbox. Copy its public key, open **ngrok SSH keys**, sign in or create an account, and choose **Add SSH Key**. The page also offers a downloadable public key. Already registered this Xbox? Skip to the domain.
3. Copy the hostname assigned to your account from **ngrok Domains**. Paste it into the setup page and select **Enable remote MCP**. Kodi saves the domain, enables MCP and starts the tunnel.
4. Copy the MCP URL and bearer token into your agent’s Streamable HTTP connection. **Refresh status** shows the tunnel’s progress. Keep the token private. Switch off **Enable public MCP through ngrok** in Remote access to disconnect.

Each TV code lasts ten minutes and allows five incorrect attempts. Choose **Pair a phone** again for a new code. The setup page uses local HTTP. The agent connects over public HTTPS. An existing console identity and bearer token carry forward when pairing another phone.

[ngrok SSH keys](https://dashboard.ngrok.com/ssh-keys) · [ngrok domains](https://dashboard.ngrok.com/domains)

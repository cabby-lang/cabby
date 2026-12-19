# vpn — the computer's VPNs

```cabby
use vpn
```

A VPN sends the computer's traffic through an encrypted tunnel to
somewhere else: a provider's server (so the internet provider can't see
which sites are visited, and the sites can't see where the computer is),
or one's own network from away. This library lists the computer's VPN
connections, turns them on and off, and adds them from a provider's file.

It's NetworkManager's, which every desktop Linux has: NetworkManager does
the connecting and the encrypting, with WireGuard (built into Linux
itself) or a plugin (OpenVPN, OpenConnect, IPsec). Nothing of the kind is
Cabby's own, which is too easy to get subtly wrong. What's turned on here
is on for the whole computer, as the desktop's own VPN switch does it.

```cabby
use vpn

int main {
	if !vpn.can_use {
		println "there's no NetworkManager here"
		return 1
	}
	for C in vpn.connections {
		println C.Name, C.Kind, C.On ? "on" : "off"
	}
	vpn.result R = vpn.turn_on "Home"
	if !R.Worked {
		println "couldn't:", R.Problem
	}
}
```

| | |
|---|---|
| `bool vpn.can_use` | whether NetworkManager is here, and running |
| `list vpn.connection vpn.connections` | the computer's VPN connections |
| `vpn.result vpn.turn_on Name` | connects it (by its name, or its `Id`), waiting until it's connected or isn't |
| `vpn.result vpn.turn_off Name` | |
| `str vpn.on_now` | the one on now (`""` for none) |
| `vpn.result vpn.add_file Path` | one added from its provider's file: WireGuard's `.conf`, OpenVPN's `.ovpn`; named as the file is, and off until it's turned on |
| `vpn.result vpn.remove Name` | removed from the computer altogether |

A `vpn.connection` has `Name` ("Home", "mullvad-au-syd"), `Id`
(NetworkManager's own), `Kind` ("WireGuard", "OpenVPN", "OpenConnect",
"IPsec (strongSwan)", ...) and `On`. A `vpn.result` has `Worked`, `Name`
(for `add_file`, the name it was given) and `Problem`, NetworkManager's
words for why not ("Secrets were required, but not provided": it needs a
password, which the desktop asks for when it's turned on from there).

**Which VPN.** WireGuard is the one to choose where there's a choice:
it's small enough to have been checked thoroughly, it's in Linux itself,
and every VPN provider offers it (Mullvad, Proton VPN, IVPN). A
provider's WireGuard file goes in with `add_file`. Tailscale is a
service built on WireGuard for joining one's own computers together;
it has a program of its own (`tailscale up`), not NetworkManager's.

**Only one program's pages.** A VPN turned on here is the whole
computer's. For a browser's private window alone, a proxy is what's
wanted: WireGuard's userspace proxy (wireproxy) or Tor, given to a
[web](web.md) session with `set_proxy`.

On a Mac there's no NetworkManager, so `can_use` is false.

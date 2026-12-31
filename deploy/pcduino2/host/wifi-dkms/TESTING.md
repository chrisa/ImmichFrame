# Local test, 31 December 2026

Hardware: pcDuino2, RTL8188EUS USB 0bda:8179 rev D, firmware 28.0.
Kernel: Debian 6.12.122+deb13-armmp. AP BSSID 04:18:d6:c1:ae:66.
Wi-Fi power saving was already off and USB power/control was on.
The AP group rekey interval was temporarily set to 60 seconds by the user.

The workstation (192.168.3.240, wired LAN) sent UDP broadcasts to
192.168.3.255:45999, in bursts of 10 packets spaced 50 ms apart, every
10 seconds. The frame captured these packets without promiscuous mode:

```sh
sudo tcpdump -p -n -l -i wlx08d83321f2c2 \
  'udp and src host 192.168.3.240 and dst port 45999'
```

## Unpatched baseline

11:21:05-11:23:25: 140 packets sent, 55 captured; zero kernel capture drops.
Group renewals completed at 11:21:12, 11:22:12 and 11:23:12.
Reception stopped entirely from the 11:22:12 renewal until the 11:23:12
renewal, despite unicast SSH remaining connected. Reception worked on either
side of that interval. This reproduced the alternating group-rekey blackout.

## Patched driver

Built and installed pcduino-wifi/6.12.122-1 through DKMS. A detached
systemd job reloaded rtl8xxxu at 11:26:52; Wi-Fi reconnected at 11:26:58.
The loaded module exposed version 6.12.122-1 in sysfs. The temporary rollback
timer was cancelled after reconnecting.

11:27:37-11:31:02: 200 packets sent, 159 captured; zero kernel capture drops.
Group renewals completed at 11:28:12, 11:29:12 and 11:30:12. Every one of
the 20 bursts received packets (5-10 per burst). There were no minute-long
blackouts or further disconnections. ImmichFrame, Weston and Tailscale
remained active; the photo server returned HTTP 200.

This short test supports the group-key slot fix. Some broadcast packet loss
remains; it does not establish loss-free Wi-Fi or replace a longer soak test.
The user should restore the AP's previous group rekey interval after testing.

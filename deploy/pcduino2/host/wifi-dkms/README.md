# rtl8xxxu broadcast reception fix

Source: Linux v6.12.122, drivers/net/wireless/realtek/rtl8xxxu.
Original licences and copyright notices are retained in the source files.

Backport of Krzysztof Sokolowski's v2 patch, "wifi: rtl8xxxu: keep group
keys in the default key slots", posted 20 December 2026:
https://lore.kernel.org/linux-wireless/20261220-rtw-next-v2-1-cd1e04506a1b@gmail.com/

The change reserves CAM entries 0-3 for default keys, installs station group
keys at their key index, and allocates other keys from entry 4 onwards.
Occupied/exhausted entries return EOPNOTSUPP for mac80211's software fallback.
No cipher, authentication or rekey policy is changed. A local MODULE_VERSION
identifies the loaded backport.

Install with `bash host/install-wifi-dkms.sh` from deploy/pcduino2 on the board.
DKMS rebuilds automatically for 6.12 updates; reassess on a new kernel series.
The Debian module remains intact and the override is in updates/dkms.

Loading requires reboot or a Wi-Fi module reload, which disconnects SSH.
Remove with `sudo dkms remove -m pcduino-wifi -v 6.12.122-1 --all`, then reboot.

For testing, temporarily set the AP group rekey interval to 60 seconds, then
compare received broadcast packets across several renewals and restore the
original AP setting. Packet captures must use `tcpdump -p` to avoid changing
the interface receive mode.

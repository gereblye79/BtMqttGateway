# BtMqttGateway5Nk

## Helyi beállítások

1. Másold a `secrets.example.h` fájlt `secrets.h` néven ugyanebbe a mappába.
2. A `secrets.h` fájlban add meg a Wi-Fi hálózat nevét és jelszavát, az MQTT
   kiszolgálók címeit és portjait, az MQTT felhasználónevet és jelszót, valamint
   az OTA-frissítés jelszavát.
3. Az MQTT-címeket és -portokat azonos sorrendben add meg: az első címhez az első
   port tartozik. A listák hossza legyen azonos. A program sorban próbálja a
   kiszolgálókat.
4. Nyisd meg és fordítsd le az Arduino IDE-ben a `BtMqttGateway5Nk.ino` fájlt.

A `secrets.h` fájlt a `.gitignore` kizárja a Gitből, de nem titkosítja. Ne
töltsd fel vagy oszd meg ezt a fájlt. Ha korábban már Gitbe került, a kizárás
nem távolítja el a követésből vagy a Git-előzményekből: távolítsd el onnan is,
és cseréld le a nyilvánosságra került jelszavakat.

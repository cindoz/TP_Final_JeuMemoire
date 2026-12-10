import asyncio

from bleak import BleakClient, BleakScanner

# ---- Configuration Bluetooth ----
NOM_ESP32 = "JeuMemoire"


# ---- Communication Bluetooth ----
async def communiquer_avec_esp32():

    print("Recherche de l'ESP32...")

    appareil = await BleakScanner.find_device_by_name(
        NOM_ESP32,
        timeout=10.0
    )

    if appareil is None:
        print("ESP32 introuvable")
        return

    async with BleakClient(appareil) as client:

        print("ESP32 connecte !")

        while client.is_connected:
            await asyncio.sleep(1)


if __name__ == "__main__":
    asyncio.run(communiquer_avec_esp32())
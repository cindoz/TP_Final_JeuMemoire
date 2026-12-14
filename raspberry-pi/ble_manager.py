import asyncio

from bleak import BleakClient, BleakScanner

from game import modifier_connexion, obtenir_etat, traiter_action

UUID_ACTION = "6e400003-b5a3-f393-e0a9-e50e24dcca9e"
UUID_ETAT = "6e400002-b5a3-f393-e0a9-e50e24dcca9e"


async def communiquer_avec_esp32():
    """Maintient la connexion BLE et synchronise les actions et l'état."""
    while True:
        try:
            print("Recherche de JeuMemoire...", flush=True)
            appareil = await BleakScanner.find_device_by_name(
                "JeuMemoire", timeout=10
            )
            if appareil:
                async with BleakClient(appareil) as client:
                    actions = asyncio.Queue()
                    boucle = asyncio.get_running_loop()

                    def recevoir(_, donnees):
                        boucle.call_soon_threadsafe(
                            actions.put_nowait, bytes(donnees)
                        )

                    await client.start_notify(UUID_ACTION, recevoir)
                    modifier_connexion(True)
                    print("ESP32 connecté !", flush=True)
                    dernier_etat = None

                    while client.is_connected:
                        try:
                            action = (
                                await asyncio.wait_for(actions.get(), timeout=0.2)
                            ).decode().strip()
                            print("Action reçue :", action, flush=True)
                            retour = traiter_action(action)
                            if retour:
                                await client.write_gatt_char(
                                    UUID_ETAT, retour.encode(), response=True
                                )
                        except asyncio.TimeoutError:
                            pass
                        except UnicodeError:
                            print("Action invalide", flush=True)

                        etat = obtenir_etat()
                        if etat != dernier_etat:
                            await client.write_gatt_char(
                                UUID_ETAT, etat.encode(), response=True
                            )
                            dernier_etat = etat
                            print("Etat envoyé :", etat, flush=True)
        except Exception as erreur:
            print("Erreur BLE :", erreur, flush=True)
        finally:
            modifier_connexion(False)

        await asyncio.sleep(3)
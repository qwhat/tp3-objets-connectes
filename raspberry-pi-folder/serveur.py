import json
import os
import asyncio
import threading

from bleak import BleakClient, BleakScanner
from bleak.exc import BleakError
from flask import Flask, render_template, request, redirect, url_for

DEVICE_NAME = "BogdanJustin32"
SERVICE_UUID = "4fafc201-1fb5-459e-8fcc-c5c9c331914b"
CODE_UUID = "beb5483e-36e1-4688-b7f5-ea07361b26a8"
ALLCLEAR_UUID = "19b10000-e8f2-537e-4f6c-d104768a1214"

app = Flask(__name__)

def charge_db():
    with open("db.json","r") as f:
        return json.load(f)

def save_db(data):
    with open("db.json","w") as f:
        json.dump(data, f, indent=4)


async def ble_main():

    await asyncio.sleep(2)

    while True:
        try:
            print(f"Scanning for {DEVICE_NAME} ({SERVICE_UUID})...")
            device = await BleakScanner.find_device_by_filter(
                lambda dev, adv: (
                    SERVICE_UUID.lower() in [u.lower() for u in (adv.service_uuids or [])]
                    or (adv.local_name or "") == DEVICE_NAME
                    or (dev.name or "") == DEVICE_NAME
                ),
                timeout=15.0,
            )

            if device is None:
                print("Device not found. Attempt again in 5")
                await asyncio.sleep(5)
                continue

            print(f"Found {device.name} [{device.address}]")

            async with BleakClient(device) as client:
                async def on_password_check(characteristic, data: bytearray):
                    
                    
                    received = data.decode("utf-8").strip()
                    print(f"received {received}")

                    if not received:
                        return

                    db = charge_db()

                    matched_user = None
                    for user in db.get("users",[]):
                        if user["password"] == received:
                            matched_user = user["user"]
                            break

                    is_valid = False
                    if matched_user is not None:
                        is_valid = True

                    db.setdefault("attempts",[]).append({
                        "combination": received,
                        "success": is_valid,
                        "user": matched_user
                    })
                    save_db(db)

                    if is_valid:
                        payload = b"\x01"
                    else:
                        payload = b"\x00"
                    print(f"payload {payload}")
                    await client.write_gatt_char(ALLCLEAR_UUID, payload)

                await client.start_notify(CODE_UUID, on_password_check)

                while client.is_connected:
                    await asyncio.sleep(1)

        except (BleakError, OSError, asyncio.TimeoutError) as error:
            print(f"Bluetooth error: {error}. Retry in 5")
            await asyncio.sleep(5)

def start_ble():
    asyncio.run(ble_main())

if os.environ.get("WERKZEUG_RUN_MAIN") == "true" or os.environ.get("FLASK_DEBUG") != "1":
    ble_thread = threading.Thread(target=start_ble, daemon=True)
    ble_thread.start()

@app.route("/", methods=["GET"])
def home():
    return render_template("home.html")

@app.route("/logs", methods=["GET"])
def logs():
    db = charge_db()
    return render_template("logs.html", attempts=db["attempts"])

@app.route("/admin", methods=["GET"])
def admin():
    db = charge_db()
    return render_template("admin.html", users=db["users"])

@app.route("/admin/add", methods=["POST"])
def add_user():
    db = charge_db()
    username = request.form.get("username")
    password = request.form.get("password")

    if username and password and password.isdigit():
        for user in db["users"]:
            if user["user"] == username or user["password"] == password:
                return redirect(url_for("admin"))
        
        
        db["users"].append({
            "user": username,
            "password": password
        })

        save_db(db)

    return redirect(url_for("admin"))

@app.route("/admin/remove/<username>", methods=["POST"])
def remove_user(username):
    db = charge_db()
    for user in db["users"]:
        if user["user"] == username:
            db["users"].remove(user)
            save_db(db)
            break
    return redirect(url_for("admin")) 

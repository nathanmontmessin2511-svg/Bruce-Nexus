"""Fixed public feeds and opt-in local controls for NEXUS 0.7. Standard library only."""
import datetime as dt
import urllib.request
import json
import math
import os
from pathlib import Path
import re
import subprocess
import time
from urllib.parse import urlsplit

FEEDS = {
    "/earth/quake": "https://earthquake.usgs.gov/earthquakes/feed/v1.0/summary/4.5_day.geojson",
    "/earth/iss": "https://api.wheretheiss.at/v1/satellites/25544",
    "/earth/solar": "https://services.swpc.noaa.gov/products/noaa-planetary-k-index.json",
    "/earth/sun": "https://services.swpc.noaa.gov/json/f107_cm_flux.json",
    "/earth/asteroid": "https://ssd-api.jpl.nasa.gov/cad.api?dist-max=0.05&date-min=now&date-max=%2B7&sort=date&limit=5",
    "/earth/weather": "https://api.open-meteo.com/v1/forecast?latitude={lat}&longitude={lon}&current=temperature_2m,wind_speed_10m",
    "/earth/air": "https://air-quality-api.open-meteo.com/v1/air-quality?latitude={lat}&longitude={lon}&current=european_aqi,pm2_5",
}
ACTIONS = ("/mac/play", "/mac/mute", "/mac/note")
CITIES = {"1": ("Paris", 48.86, 2.35), "2": ("Lyon", 45.76, 4.84),
          "3": ("Marseille", 43.30, 5.37), "4": ("Bruxelles", 50.85, 4.35),
          "5": ("Geneve", 46.20, 6.14), "6": ("Montreal", 45.50, -73.57)}


def utc(epoch):
    return dt.datetime.fromtimestamp(epoch, dt.timezone.utc).strftime("%Y-%m-%dT%H:%M:%S")


class NoRedirect(urllib.request.HTTPRedirectHandler):
    def redirect_request(self, *args, **kwargs):
        return None


def get_json(url):
    if urlsplit(url).scheme != "https":
        raise ValueError("HTTPS required")
    request = urllib.request.Request(url, headers={"User-Agent": "Nexus-Earth/0.7", "Accept": "application/json"})
    with urllib.request.build_opener(NoRedirect()).open(request, timeout=9) as response:
        raw = response.read(1048577)
    if len(raw) > 1048576:
        raise ValueError("Feed too large")
    return json.loads(raw)


def point(lat, lon, label, date, detail):
    if not (-90 <= lat <= 90 and -180 <= lon <= 180):
        raise ValueError("Invalid coordinates")
    return f"@{lat:.4f} {lon:.4f} {label} {date}\n{detail}\n{date} UTC"


def report(route, data, city):
    if route == "/earth/iss":
        return point(data["latitude"], data["longitude"], "ISS", utc(data["timestamp"]),
                     f"Where the ISS at?\nAltitude {data['altitude']:.1f} km\nVitesse {data['velocity']:.0f} km/h")
    if route == "/earth/quake":
        if not data["features"]:
            return "USGS / Aucun seisme M4.5+ sur 24 h"
        event = max(data["features"], key=lambda x: x["properties"]["time"])
        props = event["properties"]
        lon, lat, depth = event["geometry"]["coordinates"]
        return point(lat, lon, f"M{props['mag']:.1f}", utc(props["time"]/1000),
                     f"USGS / Dernier M4.5+ sur 24 h\n{props['place']}\nProfondeur {depth:.1f} km")
    if route in ("/earth/solar", "/earth/sun"):
        field = "Kp" if route == "/earth/solar" else "flux"
        latest = max((x for x in data if x.get(field) is not None), key=lambda x: x["time_tag"])
        n = float(latest[field])
        if not math.isfinite(n) or n < 0:
            raise ValueError("Bad value")
        name = f"Indice geomagnetique Kp {n:.2f} / 9" if field == "Kp" else f"Flux radio solaire F10.7 {n:.1f} sfu"
        return f"NOAA SWPC\n{latest['time_tag']} UTC\n{name}"
    if route == "/earth/asteroid":
        lines = ["NASA / JPL CAD | 7 jours", "Passages <0.05 UA / dates TDB", "Requete "+utc(time.time())+" UTC"]
        for row in data.get("data", [])[:5]:
            item = dict(zip(data["fields"], row))
            km = float(item["dist"])*149597870.7
            lines.append(f"{item['des']}  {item['cd']}  {km:,.0f} km")
        if int(data["count"]) == 0:
            lines.append("Aucun passage dans cette selection")
        return "\n".join(lines)
    name, lat, lon = city
    cur = data["current"]
    if route == "/earth/air":
        text = f"Open-Meteo / CAMS\nIndice europeen {cur['european_aqi']:.0f}\nPM2.5 {cur['pm2_5']:.1f} ug/m3"
    else:
        text = f"Open-Meteo\nTemperature {cur['temperature_2m']:.1f} C\nVent {cur['wind_speed_10m']:.1f} km/h"
    return point(lat, lon, name, cur["time"], text+"\nValeurs modelisees")


def command(args):
    return subprocess.check_output(args, timeout=6, text=True, stderr=subprocess.DEVNULL,
                                   env=dict(os.environ, LC_ALL="C")).strip()


def mac_status():
    cpu = command(["/usr/bin/top", "-l", "2", "-s", "1", "-n", "0"])
    idle = re.findall(r"([0-9.]+)% idle", cpu)
    ram = re.findall(r"PhysMem: ([^\n]+)", cpu)
    if not idle or not ram:
        raise ValueError("No readable status")
    return f"MAC / {utc(time.time())} UTC\nCPU {100-float(idle[-1]):.1f}%\nRAM {ram[-1]}\nCharge 1 min {os.getloadavg()[0]:.2f}"


class Mission:
    def __init__(self, city="1", allow_mac=False, root=None):
        self.city = CITIES[city]
        self.allow_mac = allow_mac
        self.root = root
        self.cache = {}
        self.last = -100.0

    def read(self, route):
        if route == "/mac/status":
            return (200, mac_status()) if self.allow_mac else (403, "Command Center desactive sur Mac")
        if route not in FEEDS:
            return 404, "Service inconnu"
        now = time.monotonic()
        old = self.cache.get(route)
        if old and now-old[0] < (10 if route == "/earth/iss" else 120):
            return 200, old[1]
        _, lat, lon = self.city
        data = get_json(FEEDS[route].format(lat=lat, lon=lon))
        text = report(route, data, self.city)
        self.cache[route] = now, text
        return 200, text

    def act(self, route, payload):
        if route not in ACTIONS:
            return 404, "Service inconnu"
        if not self.allow_mac:
            return 403, "Command Center desactive sur Mac"
        if time.monotonic()-self.last < 2:
            return 429, "Patienter deux secondes"
        if route != "/mac/note" and payload != "ok":
            return 400, "Confirmation absente"
        self.last = time.monotonic()
        if route == "/mac/note":
            if not self.root or not payload.isprintable() or not payload.strip():
                return 400, "Note invalide"
            path = Path(self.root) / "Notes.txt"
            if path.exists() and path.stat().st_size >= 1048576:
                return 409, "Fichier de notes plein"
            with path.open("a", encoding="utf-8") as handle:
                handle.write(f"{utc(time.time())} UTC  {payload}\n")
            return 200, "Note ajoutee / NexusBridge05/Notes.txt"
        # No client input is inserted into a script or command.
        if route == "/mac/play":
            script = 'tell application "Music" to playpause'
        else:
            script = 'set volume output muted (not (output muted of (get volume settings)))'
        command(["/usr/bin/osascript", "-e", script])
        return 200, "Commande executee sur le Mac"

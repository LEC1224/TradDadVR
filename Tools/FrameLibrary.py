"""Install the Steam Frame library art through the running client's shortcut API."""

import asyncio
import base64
import json
from pathlib import Path

import FrameSession as frame


# SteamClient.Apps artwork type, source file, per-shortcut grid suffix.
ART = ((0, "Cover.png", "p"), (1, "Hero.png", "_hero"),
       (2, "Logo.png", "_logo"), (3, "Header.png", ""))
LAYOUT = {"nVersion": 1, "logoPosition": {"pinnedPosition": "BottomLeft", "nWidthPct": 36, "nHeightPct": 84}}


def changes(shortcut, source):
    grid = shortcut.config / "grid"
    missing = {}
    for slot, filename, suffix in ART:
        image = (source / filename).read_bytes()
        if not image.startswith(b"\x89PNG\r\n\x1a\n"):
            raise SystemExit(f"Invalid Steam artwork: {filename}")
        installed = grid / f"{shortcut.app_id}{suffix}.png"
        if not installed.is_file() or installed.read_bytes() != image:
            missing[slot] = base64.b64encode(image).decode("ascii")
    return missing


# The devkit creates a prefixed name. Use the same setters as Steam Properties
# so the client updates both its live library and its own shortcuts.vdf.
UPDATE = r"""
async ({id, apk, title, devkit, images, layout}) => {
    const apps = SteamClient.Apps;
    const overview = () => appStore.GetAppOverviewByAppID(id);
    const current = overview();
    if (!current?.BIsShortcut() || ![devkit, title].includes(current.display_name))
        throw Error("Unexpected Steam shortcut");
    let subscription, timer;
    try {
        const details = await new Promise((resolve, reject) => {
            timer = setTimeout(() => reject(Error("Steam shortcut details timed out")), 5000);
            subscription = apps.RegisterForAppDetails(id, value => { if (value) resolve(value); });
        });
        if (details.strShortcutExe !== apk && details.strShortcutExe !== '"' + apk + '"')
            throw Error("Shortcut does not launch TradDadVR.apk");
    } finally {
        clearTimeout(timer);
        subscription?.unregister();
    }
    for (const [slot, data] of Object.entries(images))
        await apps.SetCustomArtworkForApp(id, data, "png", Number(slot));
    if (images[2])
        await apps.SetCustomLogoPositionForApp(id, JSON.stringify(layout));
    if (current.display_name !== title)
        apps.SetShortcutName(id, title);

    for (let i = 0; i < 50; i++) {
        const app = overview();
        if (app?.display_name === title && [0, 1, 2, 3].every(slot => appStore.GetCustomImageURLs(app, slot).length))
            return true;
        await new Promise(resolve => setTimeout(resolve, 100));
    }
    return false;
}
"""


async def publish(shortcut, images):
    # Only use the Frame's existing local Steam developer session. Never enable
    # debugging or expose the endpoint on the network.
    try:
        import aiohttp
    except ImportError:
        raise SystemExit("Updating the Steam library requires Python aiohttp on the Frame.") from None

    payload = dict(id=shortcut.app_id, apk=str(frame.APK), title=frame.TITLE,
                   devkit=frame.DEVKIT_TITLE, images=images, layout=LAYOUT)
    async with aiohttp.ClientSession() as client:
        try:
            async with client.get("http://127.0.0.1:8080/json/list", allow_redirects=False) as response:
                targets = await response.json(content_type=None)
        except (aiohttp.ClientError, ValueError):
            raise SystemExit("Cannot reach the Steam client's local developer interface on the Frame.") from None
        sockets = [t["webSocketDebuggerUrl"] for t in targets if t.get("title") == "SharedJSContext"
                   and t.get("url", "").startswith("https://steamloopback.host/")
                   and t.get("webSocketDebuggerUrl", "").startswith("ws://127.0.0.1:8080/devtools/page/")]
        if len(sockets) != 1:
            raise SystemExit("Cannot identify the Frame's Steam library session.")
        async with client.ws_connect(sockets[0]) as ws:
            await ws.send_json({"id": 1, "method": "Runtime.evaluate", "params": {
                "expression": f"({UPDATE})({json.dumps(payload)})", "awaitPromise": True, "returnByValue": True}})
            result = (await ws.receive_json()).get("result", {}).get("result", {})
            if result.get("value") is not True:
                raise SystemExit(result.get("description", "Steam did not confirm the library title and artwork."))


def install(source):
    shortcut = frame.find_shortcut()
    images = changes(shortcut, source)
    if images or shortcut.name != frame.TITLE:
        try:
            asyncio.run(asyncio.wait_for(publish(shortcut, images), timeout=30))
        except asyncio.TimeoutError:
            raise SystemExit("Steam timed out while updating the shortcut and artwork.") from None

        def saved():
            new = frame.find_shortcut()
            return (new.app_id == shortcut.app_id and new.config == shortcut.config
                    and new.name == frame.TITLE and not changes(new, source))

        frame.wait_until(saved, "Steam did not save the Trad Dad VR shortcut and artwork.", seconds=15)
    print(f"Verified Steam shortcut {shortcut.app_id}: {frame.TITLE} (cover, hero, logo, header)")


if __name__ == "__main__":
    install(Path(__file__).parent)

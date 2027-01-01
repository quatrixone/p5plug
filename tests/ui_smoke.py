"""Optional actual-browser smoke test: pip install playwright; chromium required."""
import tempfile
import threading
from pathlib import Path
from playwright.sync_api import sync_playwright
from app.hub import HubServer, Store
import os

with tempfile.TemporaryDirectory() as temp:
    store=Store(Path(temp)/"devices.json")
    for name,room,on in [("Pracovný stôl","Pracovňa",True),("Kávovar","Kuchyňa",False),("LED osvetlenie","Obývačka",True)]:
        d=store.add({"provider":"demo","name":name,"room":room})
        store.demo_set(d["id"],on)
    server=HubServer(("127.0.0.1",0),store,"ui-demo-password")
    threading.Thread(target=server.serve_forever,daemon=True).start()
    try:
        with sync_playwright() as pw:
            browser=pw.chromium.launch(executable_path=os.getenv("CHROMIUM","/usr/bin/chromium"),headless=True,args=["--no-sandbox"])
            page=browser.new_page(viewport={"width":1280,"height":800})
            errors=[]
            page.on("pageerror",lambda e: errors.append(str(e)))
            page.goto(f"http://127.0.0.1:{server.server_port}")
            page.locator('#loginForm input[name="password"]').fill("ui-demo-password")
            page.locator("#loginForm button").click()
            page.locator('[data-tab="devices"]').click()
            page.wait_for_function("document.querySelector('#onCount').textContent==='2'")
            if os.getenv("PANDA_SCREENSHOT"):page.screenshot(path=os.environ["PANDA_SCREENSHOT"],full_page=True)
            page.get_by_role("switch",name="Vypnúť Pracovný stôl").click()
            page.wait_for_function("document.querySelector('#onCount').textContent==='1'")
            page.locator("#add").click()
            page.locator('[name="name"]').fill("Test UI")
            page.locator('[name="provider"]').select_option("demo")
            page.locator("#save").click()
            page.get_by_role("heading",name="Test UI").wait_for()
            page.wait_for_function("document.querySelector('#total').textContent==='4'")
            page.on("dialog",lambda dialog:dialog.accept())
            page.locator(".device-card").filter(has_text="Test UI").get_by_role("button",name="Odstrániť").click()
            page.wait_for_function("document.querySelector('#total').textContent==='3'")
            page.set_viewport_size({"width":390,"height":844})
            assert page.evaluate("document.documentElement.scrollWidth <= window.innerWidth")
            assert not errors,errors
            browser.close()
        print("UI test passed: desktop, mobile, add, toggle, delete, no JS errors.")
    finally:
        server.shutdown();server.server_close()

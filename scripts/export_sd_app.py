"""Export a freshly built SD application and its checksum into SD_CARD/."""
from pathlib import Path
import hashlib
import shutil

Import("env")

profile = env.subst("$PIOENV")
if profile not in ("esp32dev", "barkley_s3", "barkley_s3_usb"):
    role = "STERN_IMAGES_V1" if profile == "image_viewer" else env.GetProjectOption("custom_app_role", "")
    app_id = role[6:-3].lower()
    def export_app(source, target, env):
        binary = Path(str(target[0]))
        data = binary.read_bytes()
        if data[0x50:0x70].rstrip(b"\0") != role.encode():
            raise RuntimeError("Refusing to export an image without the viewer identity")
        folder = Path(env.subst("$PROJECT_DIR")) / ("SD_CARD_S3" if env.BoardConfig().get("build.mcu") == "esp32s3" else "SD_CARD") / "apps"
        folder.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(binary, folder / (app_id + ".bin"))
        (folder / (app_id + ".sha256")).write_text(hashlib.sha256(data).hexdigest() + "  " + app_id + ".bin\n", encoding="ascii")
        print("STERN SD app ready: %s + %s.sha256" % (folder / (app_id + ".bin"), app_id))
    env.Depends("$BUILD_DIR/${PROGNAME}.bin", "$PROJECT_DIR/scripts/export_sd_app.py")
    env.AddPostAction("$BUILD_DIR/${PROGNAME}.bin",
                      env.VerboseAction(export_app, "Exporting SD application"))

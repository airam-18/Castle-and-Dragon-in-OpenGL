
from PIL import Image
from pathlib import Path

folder = Path(r"C:\Users\Mary\Desktop\CARTI\AN3\GP\ProjectGP\models\city")

for file in folder.iterdir():
    if file.suffix.lower() in [".tif", ".tiff"]:
        try:
            img = Image.open(file)
            output = file.with_suffix(".png")
            img.save(output, "PNG")
            print(f"Converted: {file.name} -> {output.name}")
        except Exception as e:
            print(f"Error: {file.name}: {e}")

print("Conversion finished!")

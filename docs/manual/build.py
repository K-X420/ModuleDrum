"""The manual: pages.py + the plugin's own pictures and sounds -> manual.html and manual.pdf.

  1. md-plugintest makes the figures (MNM_LIBRARY_DIR: a scratch folder, for the library's picture):
         MNM_LIBRARY_DIR=<scratch> MD_MANUAL=<figures> md-plugintest <MD os.syx> out.wav
  2. python docs/manual/build.py <figures> <output folder>      (Chrome or Edge prints the PDF)
  3. python docs/manual/check.py <output folder>                (looks for layout faults)

Needs numpy and pymupdf.
"""
import pathlib
import subprocess
import sys

BROWSERS = (r'C:\Program Files\Google\Chrome\Application\chrome.exe', r'C:\Program Files (x86)\Microsoft\Edge\Application\msedge.exe',
            '/Applications/Google Chrome.app/Contents/MacOS/Google Chrome', '/usr/bin/google-chrome')


def main(figs, out):
    import pages
    here = pathlib.Path(__file__).parent
    out.mkdir(parents=True, exist_ok=True)
    html = out / 'manual.html'
    html.write_text('<!doctype html><html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=1120"><title>ModuleDrum Manual</title>'
                    f'<style>{(here / "style.css").read_text("utf-8")}</style>{pages.build(figs)}</html>', 'utf-8')
    exe = next(e for e in BROWSERS if pathlib.Path(e).exists())
    subprocess.run([exe, '--headless=new', '--disable-gpu', '--no-pdf-header-footer', '--virtual-time-budget=15000',
                    f'--print-to-pdf={(out / "manual.pdf").resolve()}', html.resolve().as_uri()], check=True, capture_output=True)


if __name__ == '__main__':
    main(pathlib.Path(sys.argv[1]), pathlib.Path(sys.argv[2]))

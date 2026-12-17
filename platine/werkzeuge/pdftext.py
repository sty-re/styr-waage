"""PDF-Text seitenweise in eine Textdatei: python -I werkzeuge/pdftext.py <pdf> <out.txt>"""
import sys
import pymupdf as fitz
doc = fitz.open(sys.argv[1])
with open(sys.argv[2], "w", encoding="utf-8") as f:
    for i, p in enumerate(doc, 1):
        f.write("\n===== Seite %d =====\n" % i)
        f.write(p.get_text())
print(sys.argv[2], len(doc), "Seiten")

# Makes sample.pdf, the PDF use pdfs is tested with (tests/pdfs): two A4
# pages of text, a link to the second page and one to a web address, a
# title and author, and contents of two entries. Written out by hand, as a
# PDF is text with its places counted.
objs = []
def obj(body):
    objs.append(body)
    return len(objs)

font = obj("<< /Type /Font /Subtype /Type1 /BaseFont /Helvetica >>")
c1 = "BT /F1 24 Tf 72 760 Td (Hello from Cabby) Tj ET\nBT /F1 12 Tf 72 700 Td (Go to page two) Tj ET\nBT /F1 12 Tf 72 670 Td (Cabby on the web) Tj ET\nBT /F1 12 Tf 72 640 Td (allegro, then Allegro again) Tj ET"
c2 = "BT /F1 24 Tf 72 760 Td (The second page) Tj ET"
s1 = obj("<< /Length %d >>\nstream\n%s\nendstream" % (len(c1), c1))
s2 = obj("<< /Length %d >>\nstream\n%s\nendstream" % (len(c2), c2))
pages = 5 + 0  # placeholder fixed below
# object numbers, in order: 4 page1, 5 page2, 6 pages, 7 link1, 8 link2, 9 outline, 10 item1, 11 item2, 12 catalog, 13 info
p1 = obj("<< /Type /Page /Parent 6 0 R /MediaBox [0 0 595 842] /Contents %d 0 R /Resources << /Font << /F1 %d 0 R >> >> /Annots [7 0 R 8 0 R] >>" % (s1, font))
p2 = obj("<< /Type /Page /Parent 6 0 R /MediaBox [0 0 595 842] /Contents %d 0 R /Resources << /Font << /F1 %d 0 R >> >> >>" % (s2, font))
obj("<< /Type /Pages /Kids [%d 0 R %d 0 R] /Count 2 >>" % (p1, p2))
obj("<< /Type /Annot /Subtype /Link /Rect [72 695 200 712] /Border [0 0 0] /Dest [%d 0 R /XYZ 0 842 0] >>" % p2)
obj("<< /Type /Annot /Subtype /Link /Rect [72 665 200 682] /Border [0 0 0] /A << /S /URI /URI (https://cabby-lang.github.io/) >> >>")
obj("<< /Type /Outlines /First 10 0 R /Last 11 0 R /Count 2 >>")
obj("<< /Title (Beginning) /Parent 9 0 R /Next 11 0 R /Dest [%d 0 R /XYZ 0 842 0] >>" % p1)
obj("<< /Title (The second page) /Parent 9 0 R /Prev 10 0 R /Dest [%d 0 R /XYZ 0 842 0] >>" % p2)
cat = obj("<< /Type /Catalog /Pages 6 0 R /Outlines 9 0 R >>")
info = obj("<< /Title (A sample for Cabby) /Author (Thomas Paul Whalan) >>")
out = b"%PDF-1.4\n"
offsets = []
for i, b in enumerate(objs):
    offsets.append(len(out))
    out += ("%d 0 obj\n%s\nendobj\n" % (i + 1, b)).encode("latin-1")
x = len(out)
out += ("xref\n0 %d\n0000000000 65535 f \n" % (len(objs) + 1)).encode()
for o in offsets:
    out += ("%010d 00000 n \n" % o).encode()
out += ("trailer\n<< /Size %d /Root %d 0 R /Info %d 0 R >>\nstartxref\n%d\n%%%%EOF\n" % (len(objs) + 1, cat, info, x)).encode()
open("sample.pdf", "wb").write(out)

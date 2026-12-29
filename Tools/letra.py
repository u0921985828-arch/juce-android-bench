#!/usr/bin/env python3
"""OSWALD CON LAS CIFRAS DEL MISMO ANCHO Y CON FLECHA.

La app se escribe entera con Oswald. De fabrica sus cifras son proporcionales
(el 1 mide 0.38 y el 0 mide 0.55), asi que una lectura que cambia bailaba de
sitio; y no trae flecha, que salia con la letra del sistema.

  python3 Tools/letra.py entrada.ttf salida.ttf       (pide fonttools)

La licencia de Oswald (OFL 1.1, sin nombre reservado) permite la copia
modificada; ver THIRD-PARTY.md.
"""
import sys
from fontTools.ttLib import TTFont
from fontTools.pens.ttGlyphPen import TTGlyphPen


def main (entra, sale):
    f = TTFont (entra)
    cm, glyf, hmtx = f.getBestCmap(), f["glyf"], f["hmtx"]
    negra = f["OS/2"].usWeightClass >= 600
    ancho = 535 if negra else 520
    cifras = [cm[ord (c)] for c in "0123456789"]
    for g in cifras:
        o = glyf[g]
        o.recalcBounds (glyf)
        lsb = (ancho - (o.xMax - o.xMin)) // 2
        o.coordinates.translate ((lsb - o.xMin, 0))
        o.recalcBounds (glyf)
        hmtx[g] = (ancho, o.xMin)
        if hasattr (o, "program"): o.removeHinting()

    #  Sin kerning entre cifras: es lo que las volveria a mover.
    for lk in f["GPOS"].table.LookupList.Lookup:
        for st in lk.SubTable:
            st = getattr (st, "ExtSubTable", st)
            if st.LookupType != 2: continue
            if st.Format == 1:
                for i, g in enumerate (st.Coverage.glyphs):
                    for r in st.PairSet[i].PairValueRecord:
                        if g in cifras or r.SecondGlyph in cifras:
                            for v in (r.Value1, r.Value2):
                                for k in list (vars (v)) if v is not None else (): setattr (v, k, 0)
            else:
                for g in cifras:
                    st.ClassDef2.classDefs.pop (g, None)
                    if g in st.Coverage.glyphs:
                        st.Coverage.glyphs.remove (g)
                        st.ClassDef1.classDefs.pop (g, None)

    #  Las dos flechas, con el grueso de la letra.
    t, y, adv = (62 if negra else 46), 400, 760
    for cp, nombre, al in ((0x2192, "arrowright", False), (0x2190, "arrowleft", True)):
        pts = [(60, y - t), (430, y - t), (430, y - 190), (700, y), (430, y + 190), (430, y + t), (60, y + t)]
        if al: pts = [(adv - x, v) for x, v in pts][::-1]
        pen = TTGlyphPen (None)
        pen.moveTo (pts[0])
        for p in pts[1:]: pen.lineTo (p)
        pen.closePath()
        glyf[nombre] = pen.glyph()
        glyf[nombre].recalcBounds (glyf)
        hmtx[nombre] = (adv, glyf[nombre].xMin)
        for tb in f["cmap"].tables:
            if tb.isUnicode(): tb.cmap[cp] = nombre
    f.setGlyphOrder (glyf.glyphOrder)
    f.save (sale)


if __name__ == "__main__":
    main (*sys.argv[1:3])

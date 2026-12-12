"""Custodia del tester joystick e mouse (PCB 45x60, KiCad). Serve CadQuery: python custodia.py
Assi: x come il PCB, y = 0 lato USB e 60 lato DB9, z = 0 faccia inferiore del PCB (mm)."""
import cadquery as cq
PX, PY, PT = 45.0, 60.0, 1.6
HOLES = [(3.0, 51.5), (42.0, 51.5), (3.9, 3.9), (41.1, 3.9)]
LED = (35.45, 60 - 50.15)                              # centro del LED D1 (PCB rev 1.1)
CL, WALL, FRONT, REAR = 0.5, 2.2, 1.6, 2.2          # gioco laterale, pareti, parete DB9, parete USB
FC, RC = 0.3, 4.5                                    # gioco davanti (DB9) e dietro: il Pro Micro esce ~1 mm dal PCB, la parete parte 1 mm oltre la vecchia (1,3 + 2,2 + 1)
FLOOR, ROOF, BELOW = 2.0, 2.0, 4.6                   # fondo, tetto, spazio sotto il PCB
SPLIT = PT + 6.3                                     # piano di divisione: centro del DB9
LIP, LIPT, GAP = 1.6, 0.8, 0.2

def box(x0, x1, y0, y1, z0, z1): return cq.Workplane('XY').box(x1 - x0, y1 - y0, z1 - z0, centered=False).translate((x0, y0, z0))
def cyl(x, y, d, z0, z1): return cq.Workplane('XY').circle(d / 2).extrude(z1 - z0).translate((x, y, z0))

def make(zoccolo):
    usbz = PT + (8.5 if zoccolo else 0) + 2.54 + 1.6 + 1.3          # centro della presa USB
    top = max(14.1 + 1.0, usbz + 1.3 + 1.2)                        # interno del tetto
    X0, X1, Y0, Y1 = -CL, PX + CL, -RC, PY + FC                    # interno
    O = (X0 - WALL, X1 + WALL, Y0 - REAR, Y1 + FRONT)
    z0, z1 = -BELOW - FLOOR, top + ROOF
    outer = box(*O, z0, z1).edges('|Z').fillet(3.5).faces('>Z or <Z').edges().chamfer(0.8)
    inner = box(X0, X1, Y0, Y1, -BELOW, top).edges('|Z').fillet(1.4)
    shell = outer.cut(inner)
    # finestre: DB9 (34 x 13,6: ci entra anche il guscio della spina del joystick) e USB
    win = box(PX / 2 - 17, PX / 2 + 17, Y1 - .1, Y1 + FRONT + 1, 1.0, 14.6)
    win = win.union(box(PX / 2 - 6.75, PX / 2 + 6.75, Y0 - REAR - 1, Y0 + .1, usbz - 4.5, usbz + 4.5))
    shell = shell.cut(win)
    base = shell.intersect(box(O[0] - 1, O[1] + 1, O[2] - 1, O[3] + 1, z0 - 1, SPLIT))
    lid = shell.intersect(box(O[0] - 1, O[1] + 1, O[2] - 1, O[3] + 1, SPLIT, z1 + 1))
    # labbro sulla base e battuta nel coperchio
    ring = lambda g, h: box(X0 - LIPT - g, X1 + LIPT + g, Y0 - LIPT - g, Y1 + LIPT + g, SPLIT - .01, SPLIT + h).edges('|Z').fillet(1.4 + LIPT).cut(inner)
    base = base.union(ring(0, LIP)).cut(win)
    lid = lid.cut(ring(GAP, LIP + GAP))
    for x, y in HOLES:
        base = base.union(cyl(x, y, 8.4, -BELOW - .5, 0))
        base = base.cut(cyl(x, y, 3.4, z0 - 1, 1)).cut(cyl(x, y, 6.4, z0 - 1, z0 + 3.0))      # passaggio M3 e sede della testa
        lid = lid.union(cyl(x, y, 6.0, PT + .15, top + .5)).cut(cyl(x, y, 2.6, PT - 1, PT + 11.5))
    # le colonne anteriori non toccano il corpo del DB9
    lid = lid.cut(box(6.4, 38.6, 40, Y1, PT, 14.5))
    lid = lid.cut(cyl(LED[0], LED[1], 5.4, PT, z1 + 1))        # foro del LED RGB 5 mm (D1 del PCB, facoltativo)
    lid = lid.cut(cq.Workplane('XY').workplane(offset=z1 - 0.5).center(PX / 2, 37).text('TESTER', 8, 1, combine=False).translate((0, 0, 0)))
    lid = lid.cut(cq.Workplane('XY').workplane(offset=z1 - 0.5).center(PX / 2, 28).text('JOYSTICK & MOUSE', 4, 1, combine=False))
    lid = lid.cut(cq.Workplane('XY').workplane(offset=z1 - 0.5).center(PX / 2, 18).text('RetroFixer.it', 4.5, 1, combine=False))
    return base, lid

# scheda.step: modello 3D della scheda, nel progetto KiCad su PCBWay (va messo in ../kicad)
board = cq.importers.importStep('../kicad/scheda.step').translate((0, PY, 0))
for name, z in (('basso', False), ('zoccolo', True)):
    base, lid = make(z)
    usbz = PT + (8.5 if z else 0) + 2.54
    prom = box(PX / 2 - 9.15, PX / 2 + 9.15, -1.2, 31.8, usbz, usbz + 1.6).union(box(PX / 2 - 4, PX / 2 + 4, -2.2, 4.8, usbz + 1.6, usbz + 4.2))   # sporge ~1 mm come sulla scheda vera
    for n, s in (('base', base), ('coperchio', lid)):
        assert s.val().isValid() and len(s.solids().vals()) == 1, (name, n, len(s.solids().vals()))
        hit = sum(q.Volume() for b in (board, prom) for v in b.solids().vals() for q in [cq.Workplane(v).intersect(s).val()] if hasattr(q, 'Volume'))
        bb = s.val().BoundingBox(); print(name, n, 'interferenza %.3f mm3' % hit, 'ingombro %.1f x %.1f x %.1f' % (bb.xlen, bb.ylen, bb.zlen))
    v = base.intersect(lid); print(name, 'base/coperchio', round(sum(q.Volume() for q in v.solids().vals()), 3))
    asm = cq.Assembly(name='custodia-' + name); asm.add(base, name='base', color=cq.Color(.25, .25, .3)); asm.add(lid, name='coperchio', color=cq.Color(.45, .4, .75))
    asm.export('custodia-%s.step' % name)
    cq.exporters.export(base, 'custodia-%s-base.stl' % name, tolerance=.03)
    cq.exporters.export(lid.rotate((0, 0, 0), (1, 0, 0), 180), 'custodia-%s-coperchio.stl' % name, tolerance=.03)
    if not z:
        import vtk
        def render(parts, out, pos, foc):
            ren = vtk.vtkRenderer(); ren.SetBackground(.06, .05, .14)
            for sh, col, dz in parts:
                for q in (sh.vals() if hasattr(sh, 'vals') else [sh]):
                    pd = q.toVtkPolyData(.05, .2); m = vtk.vtkPolyDataMapper(); m.SetInputData(pd); m.ScalarVisibilityOff(); a = vtk.vtkActor(); a.SetMapper(m); a.GetProperty().SetColor(*col); a.SetPosition(0, 0, dz); ren.AddActor(a)
            w = vtk.vtkRenderWindow(); w.SetOffScreenRendering(1); w.SetSize(1100, 850); w.AddRenderer(ren)
            c = ren.GetActiveCamera(); c.SetPosition(*pos); c.SetFocalPoint(*foc); c.SetViewUp(0, 0, 1); ren.ResetCamera(); c.Zoom(1.25); w.Render()
            f = vtk.vtkWindowToImageFilter(); f.SetInput(w); f.Update(); p = vtk.vtkPNGWriter(); p.SetFileName(out); p.SetInputConnection(f.GetOutputPort()); p.Write()
        parts = [(base, (.35, .35, .45), 0), (board, (.1, .5, .25), 0), (prom, (.15, .3, .8), 0)]
        render(parts + [(lid, (.5, .45, .85), 32)], 'esploso.png', (110, 150, 90), (22, 30, 12))
        render(parts + [(lid, (.5, .45, .85), 0)], 'chiusa.png', (90, 170, 90), (22, 30, 5))
        render(parts + [(lid, (.5, .45, .85), 0)], 'retro.png', (-50, -110, 70), (22, 30, 5))

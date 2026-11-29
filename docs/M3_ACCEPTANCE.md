# M3 acceptance — 2026-11-29

Source commit d4819f1f1a9acf1e92e397be61687070c6419a4d. CI run 46322807196: all 11 jobs successful, Windows Release full log confirms 100/100 including three scene_viewer tests; expected matrix 99 headless/100 full, 796 executions. Five Python tests, Blender 5.0.1 actual export, native validator and package security passed. Windows package artifact 15334598594, ClamAV 18 files zero detections; executable SHA256 8069ae6da499cfe52817ed45868964f62936d2bac470e68b90087015bb6993f4. Separate scene artifact 15334458410 not covered by Windows package scan.

Owner reported:
```
retrogiva-tool.exe --validate-glb .\blender-smoke.glb
GLB PASS meshes=3 nodes=5 objects=5 visible=3 materials=1 images=2

retrogiva.exe --scene nonexistent.glb
Cannot open GLB

All viewer tests worked.
```

Accept functional viewer checklist on owner's Windows system based on aggregate report: imported textures/lightmaps, mirrored culling, invisible helpers, movement/reset, fog, framebuffer modes, capture, fullscreen, mouse capture and exit. No separate SCENE PASS device log or FPS supplied for M3; do not claim measured performance or independently verified GPU identity. Previous M2 hardware RTX 2080/Vulkan. Blender GUI installation/interaction and colored RGB lightmap preservation unverified (grayscale diagnostic); carry forward as nonblocking M4 validation items. No collision, gameplay, dynamic lighting or room visibility optimization yet. No local compilation performed. M3 accepted for static authored environment pipeline; M4 next.

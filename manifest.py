import json,glob,os,sys
d=sys.argv[1];parts=[{"kind":"module","digest":"","name":"slots.wasm","fuel_budget":8000000,"imports":["Send","Self","Store","StoreWrite","Random","FindMod","StoreSize"]},{"kind":"lua","digest":"","name":"panel.lua","synced":False},{"kind":"data","digest":"","path":"weapons/roulette.tdf"}]
parts+=[{"kind":"data","digest":"","path":k+"/"+os.path.basename(f)} for k in("objects3d","scripts","units") for f in sorted(glob.glob(d+"/"+k+"/*"))]
parts+=[{"kind":"data","digest":"","path":"roulette/"+os.path.basename(f),"synced":False} for f in sorted(glob.glob(d+"/roulette/*"))]
hooks=[{"hook":h,"part":"slots.wasm","export":e} for h,e in [("GameFrame","on_frame"),("UnitCreated","on_created"),("UnitDestroyed","on_destroyed"),("UnitFinished","on_finished"),("DamageAmount","on_damage"),("VeterancyLevel","on_level"),("WeaponFired","on_fired"),("CanFire","on_may_fire"),("UnitDamaged","on_hurt")]]
json.dump({"format":1,"name":"Factory roulette","version": "0.13.0","requires":{"layout":1,"hooks":1,"client_lua":1},"parts":parts,"hooks":hooks,"sends":[2,4,256,266,288,289,295,296,364,366,416],"store":798208},open(d+"/mod.json","w"),indent=1)

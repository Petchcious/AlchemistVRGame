# AGENT_SYNC — Unreal Interaction SDK Sample

อัปเดต 2026-12-22 | HEAD 706b82a | งานอยู่ใน working tree ของเครื่อง CAMT

## วิธีส่งต่องาน

- ทุก agent (Codex, Antigravity, Claude และตัวอื่น) รับงานได้ทุกขั้น ทั้งออกแบบ spec ลงมือแก้โค้ดและ asset และตรวจโค้ดหรือ regression ไม่ต้องรอ agent ใดเป็นการเฉพาะ งานไหนมี Handoff ค้างอยู่ ใครเปิดโปรเจกต์ก่อนรับไปทำต่อได้เลย
- ก่อนเริ่มให้ต่อท้ายบันทึกว่ารับงานไหน เมื่อหยุดให้บันทึกว่าทำไฟล์ไหนเสร็จ อะไรเหลือ และผลตรวจ เพื่อให้ agent ถัดไปทำต่อได้ทันที
- งานที่ agent หนึ่งทำ ควรให้อีก agent ตรวจถ้าทำได้ ผู้ตรวจระบุไฟล์ บรรทัด วิธีทำซ้ำ และความรุนแรงของปัญหา
- อ่าน AGENTS.md, README.md และบันทึกนี้ก่อนเริ่มงาน ทุกครั้งที่เปลี่ยนสถานะให้ต่อท้ายประวัติ ระบุวันที่ ผู้ทำ งาน ไฟล์ ผลตรวจ ข้อจำกัด และผู้รับช่วง เก็บบันทึกเดิมไว้
- ก่อนส่งข้ามเครื่องตรวจ git status --short เพราะ HEAD ยังไม่มีงานชุดนี้ รวมถึง Content/Characters/, Content/Gloves/, Content/Level/ และไฟล์ C++ ใหม่ ต้องส่งไฟล์จริงพร้อมบันทึกนี้

## สถานะที่รับช่วงได้

- เปิด MetaIsdkSample.uproject ด้วย UE 5.8 บน Windows ใช้ MetaXR และ MetaXRInteraction ที่ติดตั้งใน Plugins/ อ่าน Config/DefaultGame.ini สำหรับ cook directories เครื่องนี้ไม่พบ OpenXRIsdkSample.uproject
- ฉากทดสอบ Content/Level/MyTestLevel.umap เปิดด้วย /Game/Level/MyTestLevel ยืนยันหลังเปิดใหม่ว่า PlayerStart เป็น (50, -180, -68) ซม. ตามผู้ใช้ ค่า GameDefaultMap แยกจากฉากทดสอบ
- โค้ดหลักอยู่ที่ Plugins/OculusInteractionSamples/Source/OculusInteractionSamples/ เส้นทาง Public/ และ Private/ ด้านล่างอ้างจากโฟลเดอร์นี้
- บิลด์ล่าสุดผ่านเฉพาะโมดูล Editor ก่อนบิลด์ให้ตรวจงานที่ยังไม่บันทึก ปิด Editor แล้วรันจาก root ใน PowerShell

```powershell
$project = (Resolve-Path MetaIsdkSample.uproject).Path
& 'C:/Program Files/Epic Games/UE_5.8/Engine/Build/BatchFiles/Build.bat' MetaIsdkSampleEditor Win64 Development "-Project=$project" -WaitMutex -NoLiveCoding -Module=OculusInteractionSamples
```

เคยเกิด crash ตอนจบ PIE หลัง Live Coding เปลี่ยนโครงสร้าง Pawn ให้ใช้บิลด์แบบปิด Editor เมื่อเปลี่ยน layout ของคลาส ใช้ hzdb สำหรับงานที่แตะ Quest

## Architecture และประวัติงาน

1. Public/IsdkSamplePawnClass.h และ Private/IsdkSamplePawnClass.cpp — AIsdkSamplePawnClass::BeginPlay ตั้ง M_FlameGlove บนมือทั้งสองข้าง เก็บ TrackedSnapHands และสร้าง GripCircle ส่วน Tick อ่าน joint จาก ISDK เฉพาะผู้เล่น local ตรวจ confidence แปลงเป็น world space แล้วส่งต่อให้ระบบด้านล่าง
2. Private/FingerSnapGesture.h — FFingerSnapGesture::Update ตรวจนิ้วกลางแตะโป้งแล้วสะบัดเข้าฝ่ามือ แยก state ต่อข้าง Tick สุ่ม FingerSnapSounds จาก S_FingerSnap กับ S_FingerSnapFMA แล้วยิงตามกล้อง
3. Private/SnapFireball.h และ .cpp — ASnapFireball::BeginPlay, Tick, Explode ใช้ M_SnapFire ความเร็ว 1350 ซม./วินาที อายุ 0.68 วินาที sweep รัศมี 6 ซม. บน Visibility ระเบิดครั้งเดียวพร้อม S_FlameImpact ไม่มีดาเมจ
4. UpdateAlchemyHands ใช้ bPalmsTogether และ bWallReady ประกบมือเล่น S_AlchemyClap แยกมือแล้วแตะพื้นหรือผนังด้วยมือใดก็ได้หนึ่งครั้ง Private/AlchemyWall.h และ .cpp — AAlchemyWall::Tick ขยาย M_AlchemyStone ตาม normal ภายใน 0.38 วินาที พื้นสูง 185 ซม. ผนังยื่น 125 ซม.
5. Private/VRMannequin.h และ .cpp — UVRMannequin::UpdateBody และ SolveLimb ใช้กล้องกับข้อมือทำ IK ประมาณขาและการก้าว ซ่อนหัวกับมือ Manny ใช้ Content/Characters/Mannequins/Meshes/SKM_Manny_Simple.uasset และ dependencies จากเทมเพลต UE
6. UpdateLeftGrip ใช้ LeftCurl จากสี่นิ้ว เริ่มเมื่อ < 0.68 นาน 0.12 วินาที ปล่อยเมื่อ >= 0.86 เก็บ GripOrigin เป็นตำแหน่งข้อมือลบตำแหน่ง Pawn ตัดแกน Z ระยะกลาง 2.5 ซม. เต็มระยะ 20 ซม. ความเร็วสูงสุด 275 ซม./วินาที GripMaterial ส่ง Offset ให้ M_AlchemyStick ขณะ bWalking บล็อกการดีดซ้าย มือขวายังประมวลผลต่อ

วัสดุและเสียงทั้งหมดข้างต้นอยู่ใน Content/Gloves/ นามสกุล .uasset

## ผลตรวจและงานค้าง

- ผ่านใน Editor ด้วยข้อมูลจำลองแยกชุด — ตรวจการดีดเร็วกับปล่อยช้า ลูกไฟชนพื้นแล้วล้างเอฟเฟกต์ ประกบมือเรียกกำแพงบนพื้นและผนัง การย่อเข่าและตำแหน่งเท้า
- สำเนาทดสอบ PIE ใช้ UpdateLeftGrip กับค่าจำลอง ตรวจวงเปิด/ปิด ระยะกลาง เดิน วิ่ง ถอย และด้านข้าง ผ่าน ใช้คำสั่ง summon สร้างลูกไฟระหว่างเดิน จึงยังขาดการทดสอบเส้นทางดีดมือขวาจริงพร้อมเดิน
- โปรเจกต์หลักบิลด์โมดูลผ่าน เปิด MyTestLevel ใหม่ ตรวจพบ update_left_grip, M_AlchemyStick และ SnapFireball แล้ว ยังไม่ได้ยืนยัน VR Preview ด้วยมือจริงหรือ Android package

### Handoff to Claude

- **Goal:** ตรวจระบบเดินพร้อมยิงและบันทึกผลก่อนส่งงานแก้ให้ Antigravity
- **Files to touch:** AGENT_SYNC.md เท่านั้น อ่าน Public/IsdkSamplePawnClass.h, Private/IsdkSamplePawnClass.cpp, Private/FingerSnapGesture.h และ Private/SnapFireball.cpp
- **Action Steps:** 1. ตรวจ Tick และ UpdateLeftGrip ตอนสลับมือหรือ tracking หาย 2. ตรวจการชนและการประกบมือยกเลิกเดิน 3. บันทึกผลแยก static review, PIE และ VR พร้อมขั้นตอนทำซ้ำ
- **Acceptance Criteria:** กำซ้ายแล้ววงฟ้าขึ้น ระยะกลางไม่เคลื่อน ดันไกลขึ้นวิ่ง แบมือหรือ tracking ซ้ายหายแล้วหยุด วงดับ ดีดขวาขณะเดินเกิดเสียงและลูกไฟหนึ่งลูกต่อครั้งโดยยังเดินต่อ ประกบมือหยุดเดินและเรียกกำแพงได้ครั้งเดียว ตรวจว่าจุดเกิดเดินได้และไม่ทะลุผนัง
- **Constraints:** รักษา PlayerStart และงานผู้ใช้ ห้ามระบุว่าผ่านบนอุปกรณ์จริงหากใช้ข้อมูลจำลอง ให้แยกข้อสังเกตออกจากบั๊กที่ทำซ้ำได้

## บันทึกส่งต่อ

- 2026-12-22 | Codex | สร้าง AGENT_SYNC.md จาก working tree และผลตรวจในเซสชัน | รอ Claude ตรวจและผู้ใช้ลอง VR Preview
- 2026-12-22 | Claude | ผู้ใช้สั่งให้ Claude แก้โค้ดเอง: การเดินด้วยมือซ้ายไม่ตรง และเพิ่มปรับความสูงสำหรับ debug | ไฟล์: IsdkSamplePawnClass.h/.cpp, VRMannequin.h | ล็อกทิศหน้าตอนเริ่มกำ (GripYaw) ดูดทิศเข้าแกนหน้า/หลัง/ซ้าย/ขวาเมื่อห่างแกนไม่เกิน 30 องศา; PageUp/PageDown ปรับความสูงครั้งละ 5 ซม. (จำกัด ±60), Home รีเซ็ต, ปิดใน Shipping | ตรวจ: อ่าน diff และจำลองสูตรดูดมุมด้วย C++ แยก ยังไม่ได้ build, PIE หรือ VR | มีการเปลี่ยน layout ของคลาส ต้องปิด Editor ก่อน build | รอผู้ใช้ build และลอง
- 2026-12-22 | Claude | เปลี่ยนเสียงประกบมือ: Reimport With New File ให้ /Game/Gloves/S_AlchemyClap จาก SourceAudio/fma_clap_chime.wav แล้วบันทึก ไม่แก้โค้ด | สำรองของเดิมที่ Saved/Backup/S_AlchemyClap.uasset.bak | ตรวจ: waveform เปลี่ยนและไฟล์ asset ถูกบันทึก ยังไม่ได้ฟังใน PIE หรือ VR | รอผู้ใช้ลองฟัง

## 2026-12-22 | Codex | Spec พร้อมส่งต่อ — เอฟเฟกต์แปรธาตุและกำแพงต่อเนื่อง

สถานะ ออกแบบแล้ว รอ Antigravity ลงมือ ยังไม่ได้บิลด์หรือทดสอบฟีเจอร์นี้ ข้อตกลงตั้งต้นคือประกบมือหนึ่งครั้งต่อกำแพงหนึ่งชิ้น รวมถึงชิ้นต่อจากกำแพงเดิม

### Handoff to Antigravity

- **Goal:** ประกบมือ แยกมือ แตะพื้น ผนัง หรือกำแพงที่สร้างเสร็จแล้วด้วยมือใดก็ได้ ให้กำแพงงอกตามผิวพร้อมประกายไฟฟ้าสีฟ้าและเสียงหิน
- **Files to touch:** ใน Plugins/OculusInteractionSamples/Source/OculusInteractionSamples/ แก้ Private/IsdkSamplePawnClass.cpp, Private/AlchemyWall.h และ Private/AlchemyWall.cpp เพิ่ม Content/Gloves/M_WallArc.uasset, Content/Gloves/S_WallRise.uasset, Content/Gloves/ATT_WallRise.uasset และ SourceAudio/wall_rise.wav บันทึกผลใน AGENT_SYNC.md
- **Action Steps:**
  1. ใน AIsdkSamplePawnClass::UpdateAlchemyHands เปลี่ยนเงื่อนไขที่ข้าม Cast<AAlchemyWall>(Hit.GetActor()) ทุกชิ้น ให้ข้ามเฉพาะกำแพงที่ !IsFullyRaised() เพิ่ม AAlchemyWall::IsFullyRaised() const โดยใช้ Age และ GrowthDuration = 0.38f ร่วมกับ Tick คง Visibility sweep และตัวกรองเดิมรวมถึงด้านล่าง ห้ามใช้กำแพงที่ยังงอกเป็นฐาน
  2. เมื่อ bWallReady และแยกมือแล้ว ใช้ Hit.ImpactPoint และ Hit.ImpactNormal ของหน้าที่แตะจริง สร้างชิ้นใหม่แยกจากชิ้นเดิมด้วย MakeFromZY ใช้แกนสำรองถ้า Across ขนานกับ Normal สำเร็จแล้วตั้ง bWallReady=false และ return ทันที การแตะไม่ผ่านหรือ spawn ล้มเหลวให้เก็บสิทธิ์ไว้
  3. ใน AAlchemyWall::BeginPlay เรียก PlayRiseEffects() หนึ่งครั้ง ใช้ระนาบ local XY ที่ฐานยกจากผิว 1 ซม. เปิดวัสดุ unlit สีฟ้าขาวเป็นวงแปรธาตุขยายพร้อมเส้นไฟฟ้าแตกแขนงจากจุดสัมผัส ให้เส้นยังเห็นรอบขอบหิน ปิด collision/shadow ของ FX ปรับพารามิเตอร์ Progress ของ dynamic material จาก Tick และลบเฉพาะ FX เมื่อครบ 0.38 วินาทีก่อนปิด tick คง Stone และ BlockAllDynamic ไว้
  4. สร้างเสียงต้นฉบับ mono มีเสียงไฟฟ้าแตกตอนเริ่ม เสียงหินครูดระหว่างงอก และกระแทกตรง 0.38 วินาที เล่น S_WallRise ครั้งเดียวที่ฐานด้วย PlaySoundAtLocation พร้อม ATT_WallRise แบบ spatialized ให้ลดระดับตามระยะ ห้ามเล่นซ้ำใน Tick โหลด asset ผ่าน hard reference และให้กำแพงทำงานได้แม้ FX หรือเสียงขาด
  5. บิลด์ OculusInteractionSamples ทดสอบ PIE ที่ /Game/Level/MyTestLevel แล้วให้ Claude ตรวจ ระบุผลจำลองแยกจาก VR จริง
- **Acceptance Criteria:** ประกบแล้วได้ยิน S_AlchemyClap เดิมครั้งเดียว แตะพื้นด้วยซ้ายเกิด A สูง 185 ซม. ประกบใหม่แตะด้านข้าง A ด้วยขวาเกิด B ยื่น 125 ซม. ประกบใหม่แตะ B เกิด C ได้ ทดสอบผนังฉากและด้านบนด้วย ทุกชิ้นมี FX และเสียงที่ฐานหนึ่งชุด แตะค้าง สองมือแตะพร้อมกัน หรือแตะซ้ำก่อนประกบใหม่ไม่เกิดชิ้นเกิน แตะระหว่างงอกไม่สร้างซ้อน เมื่อครบเวลาต้องยังชนกำแพงได้และไม่มี FX ค้าง
- **Constraints:** รักษา S_AlchemyClap ที่ Claude เพิ่งเปลี่ยน, GripYaw, ระบบปรับความสูง, ดีดนิ้ว, เดิน, PlayerStart และฉากเดิม ห้ามแก้ไฟล์นอกขอบเขตข้างต้น

### 2026-12-22 | Codex | ดำเนินการตามคำสั่งผู้ใช้แล้ว — รอ Claude ตรวจ

- แก้ Private/IsdkSamplePawnClass.cpp, Private/AlchemyWall.h และ Private/AlchemyWall.cpp ตามสเปกด้านบน เพิ่ม Content/Gloves/{M_WallArc,ATT_WallRise,S_WallRise}.uasset และ SourceAudio/wall_rise.wav
- บิลด์ MetaIsdkSampleEditor Win64 Development -Module=OculusInteractionSamples ผ่าน เปิด MyTestLevel กลับแล้ว ทดสอบ PIE ผ่าน UpdateAlchemyHands ด้วยพิกัดจำลอง พื้น A สูง 185 → ด้านข้าง B ยื่น 125 → ด้านบน C สูง 185 ซม. และผนังฉากยื่น 125 ซม. สองมือพร้อมกันและแตะค้างเกิดหนึ่งชิ้น ตรวจ WallArc ตอนเริ่มและเหลือ Stone เมื่อเสร็จ ทดสอบแตะก่อนเสร็จจำนวนคงที่ 5 แล้วแตะอีกครั้งหลังเสร็จได้ 6
- ตรวจ shader compile และโหลดเสียง mono 1 วินาทีพร้อม spatialization แล้ว ยังไม่ได้ฟังตำแหน่งเสียงหรือดูภาพด้วยแว่นจริง
- Claude ตรวจ UpdateAlchemyHands, IsFullyRaised, PlayRiseEffects และ Tick รวมถึงการแตะส่วนบน การคงสิทธิ์เมื่อชิ้นฐานยังงอก และความชัดของภาพ/เสียงใน VR จดผลที่นี่

## 2026-12-22 | Claude | Spec พร้อมส่งต่อ — Inventory แบบกระเป๋าข้อมือซ้ายและช่องหยิบเร็ว

สถานะ ออกแบบแล้วตามที่ผู้ใช้สั่ง agent ใดก็รับไปทำได้ (2026-12-22 Claude เริ่มลงมือตามคำสั่งผู้ใช้ ดูบันทึกความคืบหน้าท้ายไฟล์) ยังไม่ได้บิลด์หรือทดสอบ ผู้ใช้ยังไม่ได้ระบุประเภทของ จำนวน และการซ้อน spec จึงใช้ค่าตั้งต้นในหัวข้อ "สมมติฐาน" ถ้าผู้ใช้แก้ให้ปรับตามนั้น (อัปเดต: ผู้ใช้ระบุประเภทของแล้ว ดูหัวข้อสมมติฐาน) ตรวจแล้วว่า plugin ใน Plugins/MetaXRInteraction/ มี UIsdkGrabbableComponent, UIsdkGrabberComponent, UIsdkHandFingerPinchGrabRecognizer และ UIsdkPokeInteractable แต่ยังไม่ได้ตรวจ API ภายในของแต่ละคลาส

### หลักออกแบบ — ห้ามชนท่าที่มีอยู่

- มือซ้ายกำ (LeftCurl < 0.68) คือเดิน: inventory ใช้มือซ้ายแบเท่านั้น ห้ามใช้ท่ากำมือซ้ายเปิดหรือหยิบ
- มือขวาแตะนิ้วกลางกับโป้งแล้วดีดคือลูกไฟ: หยิบของด้วย pinch นิ้วชี้กับโป้ง ขณะมือขวาถือของต้องไม่ยิงลูกไฟ
- ประกบฝ่ามือคือกำแพง: ขณะกระเป๋าเปิดหรือมือขวาถือของจากกระเป๋า ห้ามตั้ง bWallReady
- ห้ามติด UI กับกล้อง ทุกอย่างติดมือหรือลำตัว

### สมมติฐาน (ค่าตั้งต้นจนกว่าผู้ใช้จะยืนยัน)

- กระเป๋าข้อมือ 6 ช่อง ช่องหยิบเร็ว 2 ช่องที่สะโพกซ้ายและขวา
- ผู้ใช้ยืนยันแล้ว: ของมีสองประเภท วัตถุดิบแปรธาตุ (Ingredient) ซ้อนได้ ค่าตั้งต้น MaxStack 20 และวงแหวนแปรธาตุ (Circle) หนึ่งวงต่อช่อง MaxStack 1
- ส่วนนี้ยังไม่เชื่อมกับระบบแปรธาตุ การสวมวงแหวนและใช้วัตถุดิบตอนประกบมืออยู่ใน "Spec ส่วนที่ 2" ด้านล่าง แต่ต้องเก็บ ItemType ไว้ให้งานนั้นอ่านได้ ไม่มี save/load ข้ามเซสชัน

### Handoff (agent ใดก็ได้)

- **Goal:** หงายฝ่ามือซ้ายแบออกเข้าหาหน้าเพื่อเปิดกระเป๋า เห็นของจิ๋ว 3D เรียงโค้งเหนือฝ่ามือ ใช้มือขวา pinch ดึงของออกมาเป็นขนาดจริง ถือของไปใกล้ข้อมือซ้ายแล้วปล่อยเพื่อเก็บเข้า และเอื้อมไปที่สะโพกเพื่อหยิบหรือเก็บของในช่องหยิบเร็วโดยไม่ต้องมอง
- **Files to touch:** ใน Plugins/OculusInteractionSamples/Source/OculusInteractionSamples/ เพิ่ม Public/InventoryItemDefinition.h, Public/InventoryComponent.h, Private/InventoryComponent.cpp, Private/WristPouch.h, Private/WristPouch.cpp, Private/InventoryItemActor.h, Private/InventoryItemActor.cpp แก้ Public/IsdkSamplePawnClass.h และ Private/IsdkSamplePawnClass.cpp เพิ่ม asset ทดสอบ Content/Inventory/DA_TestStone.uasset, DA_TestSulfur.uasset, DA_TestCircle.uasset, S_PouchOpen.uasset, S_PouchStore.uasset และ M_PouchSlot.uasset บันทึกผลใน AGENT_SYNC.md ถ้าต้องเพิ่ม dependency ใน .Build.cs ให้ระบุไว้ในบันทึก
- **Action Steps:**
  1. **ข้อมูล:** UInventoryItemDefinition : UPrimaryDataAsset มี DisplayName (FText), ItemType (UENUM EInventoryItemType { Ingredient, Circle }), WorldClass (TSubclassOf<AInventoryItemActor>), PreviewMesh (UStaticMesh จิ๋ว), PreviewScale (ค่าตั้งต้น 0.25), MaxStack (int32 ≥ 1 ถ้า ItemType เป็น Circle ให้บังคับเป็น 1 ใน PostLoad/validation) FInventorySlot มี Item กับ Count UInventoryComponent : UActorComponent มี TArray<FInventorySlot> PouchSlots (6) และ QuickSlots (2) ฟังก์ชัน TryAdd(Item, Count) คืนจำนวนที่ใส่ไม่ได้ ใส่ช่องที่ซ้อนได้ก่อนแล้วจึงช่องว่าง TakeOne(Pocket, Index) และ delegate OnInventoryChanged ห้ามมี logic แสดงผลในคอมโพเนนต์นี้
  2. **เปิด/ปิดกระเป๋า:** เพิ่ม AIsdkSamplePawnClass::UpdateWristPouch เรียกใน Tick หลัง UpdateLeftGrip ใช้ joint ซ้ายที่ผ่านการตรวจ confidence แล้ว เปิดเมื่อ dot(palm normal, ทิศจากฝ่ามือไปตา) ≥ 0.70 และ LeftCurl ≥ 0.86 ต่อเนื่อง 0.20 วินาที และ !bWalking ปิดเมื่อ dot < 0.45 หรือ LeftCurl < 0.68 หรือ tracking ซ้ายหาย ปิดทันทีถ้าเริ่มเดิน เล่น S_PouchOpen ตอนเปิด
  3. **แสดงผล:** AWristPouch spawn ครั้งเดียวใน BeginPlay ซ่อนไว้ ห้าม spawn ใหม่ทุกครั้งที่เปิด ขณะเปิดวางช่อง 6 ช่องเป็นโค้งรัศมี 9 ซม. สูง 7 ซม. เหนือฝ่ามือ หันเข้าหาตา แต่ละช่องเป็น StaticMeshComponent ของ PreviewMesh กับเลขจำนวนเมื่อ Count > 1 วัตถุดิบแสดงเป็นก้อนจิ๋ว วงแหวนแสดงเป็นแผ่นวงกลมแบนตั้งหันหน้าเข้าหาตาให้เห็นลวดลาย หมุนช้าๆ ได้ ช่องว่างแสดง M_PouchSlot จาง ปิด collision และ shadow ทั้งหมด อัปเดตจาก OnInventoryChanged ไม่ใช่ทุก Tick
  4. **หยิบออก:** ขณะเปิด ถ้าปลายนิ้วชี้กับโป้งขวาห่างกัน ≤ 2 ซม. ภายในรัศมี 4 ซม. ของช่องที่มีของ ให้ TakeOne แล้ว spawn WorldClass ที่จุด pinch และส่งให้ grab ของ ISDK จับต่อทันที (UIsdkGrabbableComponent บน AInventoryItemActor กับ grabber ของมือขวาที่ rig มีอยู่) ตรวจ API จริงของ grabber ก่อนว่าบังคับเริ่ม grab ได้ไหม ถ้าไม่ได้ให้ spawn ไว้ที่จุด pinch แล้วให้ผู้เล่น pinch ซ้ำ และบันทึกว่าใช้ทางไหน ระหว่าง frame นั้นถึงตอนปล่อยของ ห้าม FFingerSnapGesture ขวายิงลูกไฟ
  5. **เก็บเข้า:** AInventoryItemActor รู้ว่าตัวเองถูกปล่อยจาก grab ถ้าตอนปล่อยอยู่ห่างข้อมือซ้าย ≤ 15 ซม. หรืออยู่ในรัศมี 10 ซม. ของช่องหยิบเร็ว ให้ TryAdd เข้า pocket นั้น ถ้าใส่ได้หมดให้หดลงใน 0.15 วินาทีแล้ว Destroy เล่น S_PouchStore ถ้าเต็มให้ตกลงพื้นตามฟิสิกส์ปกติ ของที่ไม่ได้มาจากกระเป๋าแต่มี AInventoryItemActor ต้องเก็บได้เหมือนกัน
  6. **ช่องหยิบเร็ว:** ตำแหน่งสะโพกซ้ายและขวาคำนวณจากกล้องกับ UVRMannequin (ใช้ Heading และ StandingHeight เดียวกับร่าง ไม่ใช้ pitch ของหัว) ห่างแกนลำตัว 18 ซม. ต่ำกว่าตา 0.55 × StandingHeight มองไม่เห็น ให้ใช้แค่ haptic หรือเสียงเบาเมื่อมือเข้าระยะ 10 ซม. pinch ด้วยนิ้วชี้-โป้งมือใดก็ได้เพื่อหยิบ ถ้ามือซ้าย pinch แล้วกำต่อ ไม่ต้องเริ่มเดินจนกว่าจะปล่อยของ
  7. **ป้องกันท่าชนกัน:** ใน UpdateAlchemyHands ไม่ตั้ง bWallReady ขณะ bPouchOpen หรือมือใดถือของจาก inventory ใน UpdateLeftGrip ไม่เริ่มเดินขณะมือซ้ายถือของ
  8. **ทดสอบ:** ใส่ DA_TestStone 25 ชิ้น (ต้องแยกเป็นช่อง 20 กับ 5), DA_TestSulfur 3 ชิ้น และ DA_TestCircle 2 วง (ต้องอยู่คนละช่อง) ตอน BeginPlay ใน MyTestLevel เพื่อทดสอบ ปิดใน Shipping บิลด์แบบปิด Editor (คลาส Pawn เปลี่ยน layout) แล้วทดสอบ PIE และให้ Claude ตรวจ
- **Acceptance Criteria:** หงายมือซ้ายแบเข้าหาหน้าแล้วกระเป๋าเปิดใน ~0.2 วินาที เห็นของครบตามจำนวน แกว่งมือตอนเดินหรือหันฝ่ามือผ่านหน้าเร็วๆ ไม่เปิด กำมือซ้ายแล้วกระเป๋าปิดและเดินได้ตามปกติ pinch ของจิ๋วด้วยมือขวาแล้วได้ของขนาดจริงในมือ จำนวนลดหนึ่ง ระหว่างถือดีดนิ้วไม่เกิดลูกไฟ ประกบมือไม่เรียกกำแพง ปล่อยของใกล้ข้อมือซ้ายแล้วของกลับเข้าช่องและจำนวนเพิ่ม วัตถุดิบเก็บเข้ากองเดิมก่อนเปิดช่องใหม่ วงแหวนไม่ซ้อนกันเลย กระเป๋าเต็มแล้วของตกพื้น หยิบและเก็บของที่สะโพกได้โดยไม่ต้องมอง tracking มือหายระหว่างเปิดแล้วปิดโดยไม่ค้าง ไม่มีของหายหรือเพิ่มเองหลังทำซ้ำ 20 รอบ
- **Constraints:** รักษา GripYaw, ระบบปรับความสูง, ดีดนิ้ว, กำแพงต่อเนื่องและ FX ที่ Codex เพิ่งทำ, S_AlchemyClap, PlayerStart และฉากเดิม ห้ามแก้ไฟล์ใน Plugins/MetaXRInteraction/ ระบุผลจำลองแยกจาก VR จริง ตัวเลขระยะและเกณฑ์ข้างต้นเป็นค่าเริ่ม ปรับได้ถ้าทดสอบด้วยมือจริงแล้วไม่สบาย ให้บันทึกค่าที่ใช้

## 2026-12-22 | Claude | Spec ส่วนที่ 2 — สวมวงแหวนแปรธาตุเพื่อเปลี่ยนสิ่งที่ประกบมือเรียก

สถานะ ผู้ใช้สั่งให้เพิ่มในสเปก ทำหลัง inventory ส่วนที่ 1 ผ่านการตรวจแล้ว ยังไม่ได้บิลด์หรือทดสอบ ผู้ใช้ยังไม่ได้ระบุรายการวงแหวนและสิ่งที่แต่ละวงเรียก หรือว่าต้องใช้วัตถุดิบไหม ค่าในหัวข้อสมมติฐานจึงเป็นค่าตั้งต้น ตรวจโค้ดแล้ว: AIsdkSamplePawnClass::UpdateAlchemyHands (Private/IsdkSamplePawnClass.cpp ราว 386-449) spawn AAlchemyWall ที่ Hit.ImpactPoint ด้วย MakeFromZY และ AAlchemyWall::Tick ตั้งขนาด Stone เป็น relative scale (AlchemyWall.cpp บรรทัด 80-83) ดังนั้น scale ของ actor คูณขนาดกำแพงได้

### สมมติฐาน

- สวมวงแหวนได้ครั้งละหนึ่งวงที่หลังมือซ้าย (ActiveCircle) ไม่สวมวงไหนประกบมือแล้วได้กำแพงแบบเดิมทุกประการ
- วงแหวนแต่ละวงกำหนด SummonClass, SummonScale และค่าวัตถุดิบ (Cost) ได้ ค่าตั้งต้นคือไม่ใช้วัตถุดิบ
- วงแหวนไม่หมดเมื่อใช้ วัตถุดิบถูกหักเฉพาะเมื่อ spawn สำเร็จ

### Handoff (agent ใดก็ได้)

- **Goal:** ถือวงแหวนจากกระเป๋าแล้ววางแนบหลังมือซ้ายเพื่อสวม ลายวงแหวนปรากฏบนหลังถุงมือ ประกบมือแล้วแตะผิว สิ่งที่งอกขึ้นมาตามวงที่สวม ถ้าวัตถุดิบไม่พอจะได้เสียงและประกายดับ และไม่มีอะไรงอก
- **Files to touch:** Public/InventoryItemDefinition.h, Public/InventoryComponent.h, Private/InventoryComponent.cpp, Private/InventoryItemActor.cpp, Public/IsdkSamplePawnClass.h, Private/IsdkSamplePawnClass.cpp เพิ่ม Content/Inventory/DA_TestCirclePillar.uasset, S_CircleEquip.uasset และ S_CircleFizzle.uasset แก้ DA_TestCircle.uasset บันทึกผลใน AGENT_SYNC.md ห้ามแก้ AlchemyWall.h/.cpp ในส่วนนี้
- **Action Steps:**
  1. **ข้อมูลวงแหวน:** เพิ่มใน UInventoryItemDefinition (ใช้เมื่อ ItemType == Circle): SummonClass (TSubclassOf<AActor> ว่างแปลว่า AAlchemyWall), SummonScale (FVector ค่าตั้งต้น 1,1,1) และ Cost (TArray ของ {Item, Count} ที่ Item ต้องเป็น Ingredient) ใน UInventoryComponent เพิ่ม ActiveCircle (UInventoryItemDefinition* ไม่อยู่ใน PouchSlots), EquipCircle(Pocket, Index), UnequipCircle(), HasIngredients(Cost) และ ConsumeIngredients(Cost) ที่หักจากกองไหนก่อนก็ได้แต่ต้องหักครบหรือไม่หักเลย ยิง OnInventoryChanged ทุกครั้ง
  2. **สวม:** จุดสวมอยู่ที่หลังมือซ้าย ยกออกจากกลางหลังมือ 3 ซม. ตาม -palm normal ถ้าปล่อยวงแหวนที่ถือในรัศมี 6 ซม. ของจุดนี้ ให้สวม โดยการสวมมาก่อนการเก็บเข้ากระเป๋าในขั้นที่ 5 ของส่วนที่ 1 วงที่สวมอยู่เดิมกลับเข้ากระเป๋า ถ้ากระเป๋าเต็มให้ spawn วงเดิมตกพื้น เล่น S_CircleEquip ของที่ไม่ใช่วงแหวนในรัศมีนี้ให้ใช้กติกาเก็บเข้าตามเดิม
  3. **แสดงบนมือ:** เพิ่ม StaticMeshComponent ใน Pawn ติด socket หรือ bone หลังมือซ้ายของ hand mesh ISDK แสดง PreviewMesh ของ ActiveCircle แบนแนบหลังมือ เส้นผ่านศูนย์กลาง ~6 ซม. ปิด collision และ shadow ซ่อนเมื่อไม่มีวงหรือ tracking ซ้ายหาย ตรวจชื่อ bone จาก hand mesh จริงก่อน และบันทึกชื่อที่ใช้ไว้ที่นี่
  4. **ถอด:** pinch วงที่หลังมือซ้ายด้วยนิ้วชี้-โป้งขวาในรัศมี 4 ซม. แล้วลากห่าง ≥ 10 ซม. ให้ UnequipCircle และ spawn วงแหวนในมือขวาแบบเดียวกับการหยิบออกในขั้นที่ 4 ของส่วนที่ 1
  5. **ประกบมือ:** ใน UpdateAlchemyHands คงการตรวจประกบ เสียง S_AlchemyClap การ sweep และตัวกรองเดิม รวมถึงการต่อจาก AAlchemyWall ที่ IsFullyRaised() ไว้ทั้งหมด เปลี่ยนแค่ตอน spawn: ถ้ามี ActiveCircle ให้ HasIngredients(Cost) ก่อน ถ้าไม่พอให้เล่น S_CircleFizzle ที่ Hit.ImpactPoint ตั้ง bWallReady=false แล้ว return ถ้าพอให้ spawn SummonClass (หรือ AAlchemyWall) ด้วย FTransform(Rotation, ImpactPoint, SummonScale) ใช้ SpawnActor แบบ deferred หรือ transform ที่มี scale เมื่อสำเร็จให้ ConsumeIngredients แล้วตั้ง bWallReady=false ถ้า spawn ล้มเหลวให้เก็บสิทธิ์และไม่หักวัตถุดิบ
  6. **ทดสอบ:** DA_TestCircle = กำแพงปกติ (SummonClass ว่าง, scale 1, ไม่มี Cost) DA_TestCirclePillar = SummonClass AAlchemyWall, SummonScale (0.4, 0.4, 1.6), Cost หิน 2 ชิ้น ใส่ตอน BeginPlay เฉพาะ non-Shipping ร่วมกับของทดสอบของส่วนที่ 1 บิลด์แบบปิด Editor แล้วทดสอบ PIE และให้ Claude ตรวจ
- **Acceptance Criteria:** ไม่สวมวงไหนแล้วประกบได้กำแพงพื้น 185 ซม. และผนัง 125 ซม. เหมือนเดิม ปล่อย DA_TestCirclePillar ที่หลังมือซ้ายแล้วจำนวนในกระเป๋าลดหนึ่ง ลายปรากฏบนหลังมือ ประกบแตะพื้นแล้วได้เสาเรียวสูงกว่าเดิม หินลดสองชิ้น ทำซ้ำจนหินเหลือหนึ่งชิ้นแล้วประกบได้เสียง fizzle ไม่มีอะไรงอก หินไม่ลด ประกบใหม่ได้อีกเมื่อเติมหิน สลับไป DA_TestCircle แล้ววง Pillar กลับเข้ากระเป๋า ถอดวงด้วยการ pinch ลากออกได้ ปล่อยหินที่หลังมือซ้ายแล้วหินเข้ากระเป๋า ไม่สวม การสวมหรือถอดไม่ทำให้เดินหรือยิงลูกไฟ ไม่มีวงแหวนหรือวัตถุดิบหายหรือเพิ่มเองหลังทำซ้ำ 20 รอบ
- **Constraints:** ทุกอย่างในส่วนที่ 1 ยังใช้ได้ รักษา GripYaw, ระบบปรับความสูง, ดีดนิ้ว, กำแพงต่อเนื่องและ FX, S_AlchemyClap, PlayerStart และฉากเดิม ห้ามแก้ไฟล์ใน Plugins/MetaXRInteraction/ ระบุผลจำลองแยกจาก VR จริง

### 2026-12-22 | Claude | แก้ Spec ส่วนที่ 2 — วงแหวนจริงสามแบบจากผู้ใช้ (ใช้แทนหัวข้อสมมติฐานและขั้นที่ 6 ด้านบน)

ผู้ใช้กำหนดวงแหวนสามแบบ: วงแหวนไฟเรียกลูกไฟใหญ่ วงแหวนหินเรียกกำแพง และวงแหวนแปรธาตุแบบทั่วไป ผู้ใช้ส่งภาพวงทั่วไปมาด้วย (วงกลมซ้อนสองชั้น สี่เหลี่ยมจัตุรัส และสี่เหลี่ยมข้าวหลามตัดด้านใน เส้นดำพื้นโปร่ง) Claude เก็บไว้ที่ SourceArt/Circles/circle_generic.png (PNG 685×685 gray+alpha) ผู้ใช้ยังไม่ได้บอกว่าวงทั่วไปเรียกอะไร และไม่สวมวงแล้วยังประกบได้กำแพงไหม ให้ถือค่าตั้งต้นด้านล่างจนกว่าผู้ใช้ตอบ ตรวจโค้ดแล้ว: ASnapFireball (Private/SnapFireball.cpp) ใช้ค่าคงที่ FlightDuration 0.68, FlightSpeed 1350, sprite 32, sweep 6 และระเบิด sprite 160/108/64/56

**ค่าตั้งต้นที่รอผู้ใช้ยืนยัน**

- ไม่สวมวง: ประกบมือได้กำแพงแบบเดิมเพื่อไม่ทำให้ระบบที่มีอยู่เสีย
- วงทั่วไป: เรียกกำแพงแบบเดิม (ผู้ใช้ยืนยันแล้ว 2026-12-22) เป็นวงเริ่มต้นและเป็นต้นแบบลายของวงอื่น ตอนนี้วงหินกับวงทั่วไปเรียกกำแพงเหมือนกันทุกค่า ห้ามเดาความต่างเอง ถ้าผู้ใช้กำหนดภายหลังให้แก้แค่ data asset ของวงหิน
- ไม่มี Cost ในทั้งสามวงจนกว่าผู้ใช้จะกำหนด ระบบ Cost จากขั้นที่ 1 และ 5 ยังต้องทำไว้

**ลายวงแหวน**

- สร้าง T_CircleGeneric จาก circle_generic.png (compression Masks หรือ Alpha, ไม่มี sRGB, mip ปกติ)
- วงไฟ: ใช้ลายวงทั่วไปแล้วใส่สามเหลี่ยมชี้ขึ้นแนบด้านในข้าวหลามตัด (สัญลักษณ์ธาตุไฟ) เส้นหนาเท่าลายเดิม บันทึกเป็น SourceArt/Circles/circle_fire.png แล้ว import เป็น T_CircleFire
- วงหิน: ใช้ลายวงทั่วไปแล้วใส่สามเหลี่ยมชี้ลงแนบด้านในข้าวหลามตัด และเส้นแนวนอนตัดผ่านกลางสามเหลี่ยม (สัญลักษณ์ธาตุดิน) บันทึกเป็น SourceArt/Circles/circle_stone.png แล้ว import เป็น T_CircleStone
- M_CircleMark: unlit translucent สองหน้า ใช้ texture parameter เป็น mask, vector parameter Color และ scalar Glow ใช้กับทั้งของจิ๋วในกระเป๋า ลายบนหลังมือ และ item actor ขนาดจริง สีไฟ ส้มแดง สีหิน น้ำตาลอำพัน สีทั่วไป ฟ้าขาวเหมือน M_WallArc
- ของจิ๋วและ item actor ของวงแหวนใช้ plane บางหนา 0.5 ซม. พร้อม collision แบบ box สำหรับ grab ขนาดจริงเส้นผ่านศูนย์กลาง 20 ซม.

**การเรียกลูกไฟใหญ่ (วงไฟ)**

- เพิ่มใน UInventoryItemDefinition: SummonMode (UENUM { SurfaceTouch, PalmThrust }) วงหินและวงทั่วไปใช้ SurfaceTouch ตามขั้นที่ 5 ส่วนวงไฟใช้ PalmThrust
- PalmThrust: หลังประกบมือแล้ว (bWallReady) ให้แยกมือแล้วผลักฝ่ามือทั้งสองไปข้างหน้าพร้อมกัน ฝ่ามือห่างกัน ≤ 35 ซม. ความเร็วฝ่ามือทั้งคู่ตามทิศหน้าของกล้อง (ตัดแกน Z) ≥ 160 ซม./วินาที นานอย่างน้อย 2 frame และ palm normal ทั้งคู่ dot ทิศหน้า ≥ 0.5 แล้ว spawn ลูกไฟใหญ่ที่กึ่งกลางฝ่ามือ ยื่นไปข้างหน้า 15 ซม. ทิศตามกล้อง ตั้ง bWallReady=false ในโหมดนี้ห้ามแตะผิวแล้วเกิดกำแพง ถ้าไม่ผลักภายใน 2.5 วินาทีหลังแยกมือให้ยกเลิกสิทธิ์และเล่น S_CircleFizzle
- ASnapFireball: เพิ่ม public SetPower(float Power) ที่เรียกได้ก่อน BeginPlay (spawn แบบ deferred แล้ว FinishSpawning) Power คูณ sprite ตอนบิน, รัศมี sweep และ sprite ระเบิดทุกตัว เพิ่ม FlightDuration × (1 + 0.4 × (Power − 1)) และลดความเร็วเป็น 1350 / sqrt(Power) ค่า Power ตั้งต้น 1 ต้องให้ลูกไฟดีดนิ้วเดิมทำงานเหมือนเดิมทุกค่า ลูกไฟใหญ่ใช้ Power 2.5 (ตั้งใน data asset วงไฟเป็น SummonPower) ยังไม่มีดาเมจเหมือนเดิม
- ห้ามใช้ FFingerSnapGesture เรียกลูกไฟใหญ่ และการดีดนิ้วยังได้ลูกไฟขนาดปกติเสมอ ไม่ว่าจะสวมวงไหน

**Data asset ที่ใช้แทน DA_TestCircle และ DA_TestCirclePillar**

- DA_CircleGeneric: SurfaceTouch, SummonClass ว่าง (AAlchemyWall), scale 1, T_CircleGeneric
- DA_CircleStone: SurfaceTouch, SummonClass ว่าง (AAlchemyWall), scale 1, T_CircleStone
- DA_CircleFire: PalmThrust, SummonClass ASnapFireball, SummonPower 2.5, T_CircleFire
- ของทดสอบตอน BeginPlay (non-Shipping) ใส่ทั้งสามวงร่วมกับวัตถุดิบจากส่วนที่ 1 ยังคงทดสอบ Cost ได้ด้วยการตั้ง Cost หิน 2 ชิ้นชั่วคราวใน DA_CircleStone ระหว่าง PIE แล้วคืนค่าเป็นว่างก่อนบันทึก

**Acceptance Criteria เพิ่มเติม**

- สวมวงไฟแล้วลายสามเหลี่ยมชี้ขึ้นสีส้มปรากฏบนหลังมือ ประกบ แยก ผลักฝ่ามือไปข้างหน้า ได้ลูกไฟใหญ่หนึ่งลูก บินช้ากว่าและไกลกว่าลูกปกติ ระเบิดใหญ่กว่า แตะผิวระหว่างสวมวงไฟไม่เกิดกำแพง ไม่ผลักภายในเวลาได้ fizzle
- ดีดนิ้วขวาระหว่างสวมวงไฟยังได้ลูกไฟขนาดปกติหนึ่งลูก
- วงหินและวงทั่วไปได้กำแพงเหมือนเดิมรวมถึงการต่อกำแพง ลายแต่ละวงแยกออกได้ด้วยตาทั้งในกระเป๋าและบนหลังมือ
- ยกแขนผลักฝ่ามือไปข้างหน้าโดยไม่ได้ประกบก่อนไม่เกิดอะไร

### 2026-12-22 | Claude | ลงมือ Inventory ส่วนที่ 1 แล้ว — บิลด์ผ่าน ยังไม่ได้ทดสอบ PIE หรือ VR

ผู้ใช้สั่งให้ Claude ทำเอง ผู้ใช้ปิด Editor แล้ว Claude บิลด์ MetaIsdkSampleEditor Win64 Development -Module=OculusInteractionSamples ผ่าน ไม่มี error หรือ warning ยังไม่ได้เปิด PIE หรือลองด้วยมือจริง agent ใดก็ทำต่อได้

**ไฟล์ที่ทำเสร็จ** (ใต้ Plugins/OculusInteractionSamples/Source/OculusInteractionSamples/)
- ใหม่: Public/InventoryItemDefinition.h, Public/InventoryComponent.h, Private/InventoryComponent.cpp, Private/InventoryItemActor.h/.cpp, Private/WristPouch.h/.cpp
- แก้: Public/IsdkSamplePawnClass.h, Private/IsdkSamplePawnClass.cpp (Tick เก็บข้อมูลมือลง InventoryHands, UpdateInventory, StartPinch, EndPinch, HoldItem, AddTestItems, ตัวกันท่าชน), Private/VRMannequin.h (เพิ่ม GetHeading และ GetStandingHeight)

**ต่างจาก spec — ให้ตรวจ**
- การจับไม่ได้ใช้ grabber ของ ISDK: Pawn ตรวจ pinch นิ้วชี้-โป้งเอง (เริ่ม ≤ 2 ซม. ปล่อย ≥ 4 ซม.) แล้วขยับ AInventoryItemActor ตามกรอบมือ ไอเท็มไม่มี UIsdkGrabbableComponent จึงไม่ถูก rig ISDK จับซ้อน ปล่อยแล้วตกด้วยฟิสิกส์โดยไม่มีความเร็วจากมือ (ยังขว้างไม่ได้)
- ทิศฝ่ามือคำนวณจาก cross(ข้อนิ้วกลาง−ข้อมือ, ข้อนิ้วชี้−ข้อนิ้วก้อย) กลับเครื่องหมายสำหรับมือซ้าย ยังไม่ได้ยืนยันทิศด้วยมือจริง ถ้ากระเป๋าเปิดตอนคว่ำมือแทน ให้กลับเครื่องหมายบรรทัด `Normal` ใน Tick
- ช่องสะโพกอยู่ต่ำกว่าตา 0.42 × StandingHeight (spec เขียน 0.55 ซึ่งต่ำถึงต้นขา) ห่างแกนลำตัว 18 ซม. ยื่นหน้า 5 ซม. แสดงของจิ๋วเมื่อมือเข้าใกล้ 20 ซม.
- ดีดนิ้วถูกบล็อกเมื่อมือนั้น pinch อยู่ ถือของ หรือเพิ่งปล่อยของไม่ถึง 0.3 วินาที และบล็อกมือขวาตลอดที่กระเป๋าเปิด
- การประกบมือถูกบล็อกขณะกระเป๋าเปิดหรือถือของ และอีก 0.5 วินาทีหลังจากนั้น (ClapQuiet)
- ของทดสอบสร้างในโค้ดตอน BeginPlay (non-Shipping) ด้วย BasicShapes แทน DA_*.uasset: หิน 25 (ทรงกลมเทา), กำมะถัน 3 (ลูกบาศก์เหลือง), วงแหวน 2 (ทรงกระบอกแบนฟ้า ตั้ง MaxStack 20 เพื่อทดสอบว่าถูกบังคับเป็น 1)
- เสียง /Game/Inventory/S_PouchOpen และ S_PouchStore เป็น optional ยังไม่มี asset จึงยังเงียบ

**งานที่เหลือ**
1. PIE / VR Preview ด้วยมือจริงตาม Acceptance Criteria ของส่วนที่ 1 โดยเฉพาะทิศฝ่ามือ ระยะ pinch และตำแหน่งสะโพก
2. สร้างเสียง S_PouchOpen กับ S_PouchStore ใน /Game/Inventory/
3. Spec ส่วนที่ 2 (สวมวงแหวน วงไฟ/หิน/ทั่วไป) ยังไม่ได้เริ่ม

### 2026-12-22 | Claude | ลงมือ Inventory ส่วนที่ 2 (วงแหวน) แล้ว — บิลด์ผ่าน ยังไม่ได้ทดสอบ PIE หรือ VR

ผู้ใช้สั่งให้ทำต่อ บิลด์ MetaIsdkSampleEditor -Module=OculusInteractionSamples ผ่าน ไม่มี error หรือ warning ยังไม่ได้เปิด PIE หรือลองด้วยมือจริง agent ใดก็ทำต่อได้

**ไฟล์ที่แก้** (ใต้ Plugins/OculusInteractionSamples/Source/OculusInteractionSamples/)
- Public/InventoryItemDefinition.h: ECircleSummonMode {SurfaceTouch, PalmThrust}, FInventoryCost, SummonMode, SummonClass, SummonScale, SummonPower, Cost
- Public/InventoryComponent.h, Private/InventoryComponent.cpp: ActiveCircle, EquipCircle, UnequipCircle, HasIngredients, ConsumeIngredients (ครบหรือไม่หักเลย)
- Private/SnapFireball.h/.cpp: SetPower ก่อน BeginPlay; Power = 1 ให้ค่าเดิมทุกตัว
- Private/InventoryItemActor.h/.cpp: FitScale (ของจิ๋วคงสัดส่วน WorldScale แก้บั๊กส่วนที่ 1 ที่วงแหวนจิ๋วเป็นทรงกระบอกสูง)
- Private/WristPouch.cpp: ใช้ FitScale
- Public/IsdkSamplePawnClass.h, Private/IsdkSamplePawnClass.cpp: GetHandBack, UpdateCircleMark, UpdatePalmThrust, PayFor, SpawnCircleSummon, การสวม/ถอดใน StartPinch/EndPinch/UpdateInventory, โหมดเรียกใน UpdateAlchemyHands, ของทดสอบวงแหวนสามวง

**พฤติกรรม**
- สวม: ปล่อยวงแหวนที่มือขวาถือในรัศมี 6 ซม. ของจุดหลังมือซ้าย (Palm − PalmNormal × 4.5 ซม.) การสวมมาก่อนการเก็บเข้ากระเป๋า วงเดิมกลับเข้ากระเป๋า เต็มแล้วตกพื้น
- ลายบนหลังมือ: CircleMark กว้าง 6 ซม. ที่ Palm − PalmNormal × 2.8 ซม. ตามข้อมูล joint ของ ISDK ไม่ได้ติด bone ของ hand mesh
- ถอด: pinch มือขวาในรัศมี 4 ซม. ของหลังมือ แล้วลากออก ≥ 10 ซม. วงจะมาอยู่ในมือขวา
- ไม่สวมวง / วงทั่วไป / วงหิน: กำแพงแบบเดิมทุกค่า รวมถึงการต่อกำแพง
- วงไฟ (PalmThrust): ประกบ แยก แล้วผลักฝ่ามือทั้งสองไปข้างหน้า (ห่างกัน ≤ 35 ซม. ความเร็วตามทิศหน้า ≥ 160 ซม./วินาทีทั้งคู่ 2 frame ติด palm normal dot ทิศหน้า ≥ 0.5) ได้ ASnapFireball Power 2.5 ที่กลางฝ่ามือ + 15 ซม. ทิศตามกล้อง ไม่ผลักใน 2.5 วินาทีหลังแยกมือ = fizzle และเสียสิทธิ์
- Cost: วัตถุดิบไม่พอ = fizzle เสียสิทธิ์ ไม่หักของ ทั้งสามวงยังไม่มี Cost ตามที่ผู้ใช้ยังไม่กำหนด
- ดีดนิ้วยังได้ลูกไฟ Power 1 เสมอ

**ของทดสอบ** (สร้างในโค้ด non-Shipping): หิน 25, กำมะถัน 3, CircleGeneric (ฟ้า), CircleStone (น้ำตาลอำพัน), CircleFire (ส้มแดง) แทน TestCircle เดิม รวม 6 ช่องเต็มพอดี ทุกวงตั้ง MaxStack 20 เพื่อยืนยันว่าถูกบังคับเป็น 1

**งานที่เหลือ**
1. PIE / VR Preview ด้วยมือจริงตาม Acceptance Criteria ส่วนที่ 1 และ 2 โดยเฉพาะทิศฝ่ามือ (ทั้งการเปิดกระเป๋าและตำแหน่งลายหลังมือ) และเกณฑ์ผลักฝ่ามือ
2. ลายวงแหวนยังไม่ได้ทำ: ต้องสร้าง SourceArt/Circles/circle_fire.png, circle_stone.png จาก circle_generic.png, import T_Circle*, M_CircleMark และตั้งเป็น Material ของ data asset วงแหวน ตอนนี้วงแหวนเป็นทรงกระบอกแบนสีทึบ
3. เสียง optional ที่ยังไม่มี: /Game/Inventory/S_PouchOpen, S_PouchStore, S_CircleEquip, S_CircleFizzle
4. ย้ายของทดสอบในโค้ดไปเป็น DA_Circle*.uasset จริงเมื่อมีลายแล้ว

### 2026-12-22 | Claude | ลายวงแหวน — ไฟล์ภาพและโค้ดเสร็จ รอ import ใน Editor

- สร้าง SourceArt/Circles/circle_fire.png (สามเหลี่ยมชี้ขึ้น) และ circle_stone.png (สามเหลี่ยมชี้ลงพร้อมเส้นแนวนอน) จาก circle_generic.png ขนาดเดียวกัน 685×685 LA เส้นหนา 13 px ภาพเดิม: เส้นดำ (L=0) บนพื้นขาวทึบภายในวง ภายนอกโปร่ง (A=0) ดังนั้น mask ลายคือ (1 − R) × A
- โค้ด (บิลด์ผ่าน): AInventoryItemActor วงแหวนที่มี PreviewMesh และ Material จะใช้แผ่น Face วางบนจานฟิสิกส์ ตัวจานเป็นสีทึบเข้ม ApplyLook มี bPlainBody AddTestItems โหลด /Game/Inventory/MI_CircleGeneric, MI_CircleStone, MI_CircleFire แบบเงียบ ถ้ามีจะใช้ Plane เป็น PreviewMesh (ทั้งของจิ๋วและลายหลังมือ) ถ้าไม่มีจะเป็นจานสีเหมือนเดิม
- ค้าง: import T_CircleGeneric/Fire/Stone เข้า /Game/Inventory/ สร้าง M_CircleMark (Unlit, Masked, Two Sided, TextureSampleParameter2D "Pattern", VectorParameter "Color", ScalarParameter "Glow"; OpacityMask = Pattern.A; Emissive = Color × lerp(0.08, Glow, 1 − Pattern.R)) และ MI ทั้งสาม ต้องเปิด Editor

### 2026-12-22 | Claude | ลายวงแหวน — import และ material เสร็จ

- ผ่าน Unreal MCP (Editor เปิดอยู่): import /Game/Inventory/T_CircleGeneric, T_CircleFire, T_CircleStone (ค่า import ตั้งต้น) สร้าง /Game/Inventory/M_CircleMark (Surface, Masked, Unlit, Two Sided) กราฟ: TextureSampleParameter2D "Pattern" → OneMinus(R) → Lerp(A 0.08, B ScalarParameter "Glow" = 2) × VectorParameter "Color" → Emissive; Pattern.A → OpacityMask คอมไพล์ผ่านและบันทึกแล้ว
- สร้าง MI_CircleGeneric (ฟ้า 0.55,0.8,1), MI_CircleStone (0.55,0.35,0.15), MI_CircleFire (1,0.3,0.05) แต่ละอันตั้ง Pattern ของตัวเอง โค้ดใช้ Tint ของ item ทับ Color อยู่แล้ว
- ตรวจ: thumbnail ของ MI_CircleFire (Saved/Thumbs/MI_CircleFire.png) เห็นเส้นส้มเรืองและส่วนนอกวงถูกตัด ยังไม่ได้ดูของจิ๋ว ลายหลังมือ หรือหน้าของวงแหวนในโลกใน VR เพราะต้องใช้มือจริง (thumbnail ของ MI_CircleFire ถูกเก็บใน asset แต่ยังไม่บันทึก)
- ค้าง: ลองใน VR Preview ทั้งส่วนที่ 1, 2 และลาย; เสียง S_PouchOpen, S_PouchStore, S_CircleEquip, S_CircleFizzle; ย้ายของทดสอบในโค้ดไปเป็น DA_*.uasset

### 2026-12-22 | Claude | เสียง inventory เสร็จ

- สังเคราะห์ด้วย SourceAudio/make_inventory_sfx.py (Python ล้วน ไม่ใช้ไลบรารีนอก, seed 7 ทำซ้ำได้: `python SourceAudio/make_inventory_sfx.py SourceAudio`) ได้ mono 48 kHz 16-bit: pouch_open.wav 0.42 วินาที (เสียงผ้าเสียดสี + ประกายเสียงสูงขึ้น), pouch_store.wav 0.30 (เสียงหวีดลง + ป๊อป), circle_equip.wav 0.85 (ไฟฟ้าแตกสั้น + เสียงระฆังสองโน้ต + ทุ้ม), circle_fizzle.wav 0.60 (ประกายดับเป็นช่วงๆ + เสียงต่ำลง)
- import ผ่าน MCP เป็น /Game/Inventory/S_PouchOpen, S_PouchStore, S_CircleEquip, S_CircleFizzle บันทึกแล้ว ชื่อตรงกับที่โค้ดโหลดใน BeginPlay จึงไม่ต้องบิลด์ใหม่ เล่นด้วย PlaySoundAtLocation ไม่มี attenuation
- ยังไม่ได้ฟังใน PIE หรือ VR ถ้าเสียงดังหรือเบาไป ปรับ Volume ใน SoundWave หรือแก้ peak ใน main() ของสคริปต์แล้ว reimport
- ค้าง: ลองทุกอย่างใน VR Preview; ย้ายของทดสอบในโค้ดไปเป็น DA_*.uasset

### 2026-12-22 | Claude | ผู้ใช้ลอง Inventory ส่วนที่ 1, 2, ลายวงแหวน และเสียงใน VR Preview แล้ว — ใช้ได้ทุกอย่าง

- ผู้ใช้ลองด้วย Quest 3 ผ่าน VR Preview ใน MyTestLevel และแจ้งว่า "ใช้ได้ทุกอย่าง" Claude ไม่ได้เห็นภาพในแว่นเอง
- Log ของรอบนั้น (PIE ราว 93 วินาที) ไม่มี error หรือ crash จากโค้ด inventory มีเพียง LogProjectSetupTool แจ้งว่ายังไม่ได้ใช้กฎ "Update Android Manifest to support Horizon OS SDK" (แก้ที่ Tools > Meta XR Project Setup Tool ก่อน package ลง Quest) และ warning GetCurrentInteractionProfile จาก OpenXR ที่มีอยู่เดิม
- ยังไม่ได้ทดสอบบน Android package ยังไม่ได้ commit งานชุดนี้
- งานที่เหลือ (ไม่บังคับ): ย้ายของทดสอบในโค้ดไปเป็น DA_*.uasset, กำหนด Cost ของวงแหวนเมื่อผู้ใช้ตัดสินใจ, ระบบขว้างของ (ปล่อยแล้วมีความเร็วจากมือ)

### 2026-12-22 | Codex | Inventory VR และวงแปรธาตุ 4 แบบ | รอ Claude ตรวจ

- แก้ Public/IsdkSamplePawnClass.h, Private/IsdkSamplePawnClass.cpp (LoadStarterInventory, StartPinch, EndPinch, SpawnCircleSummon), Public/InventoryItemDefinition.h (PalmVolley), Private/WristPouch.h/.cpp (HighlightNearest), Private/InventoryComponent.cpp (ข้าม cost ที่ไม่ถูกต้อง), Private/AlchemyWall.cpp (วงเอฟเฟกต์ใช้ absolute scale), Config/DefaultGame.ini (cook /Game/Inventory) และบันทึก MI_CircleFire ที่ค้างไว้
- Content/Inventory/DA_{Stone,Sulfur,Platform,Pillar,Fire,Volley}.uasset แทน TestItems เปิดใช้ใน Shipping ด้วย ตั้ง Stone stack 30 เพื่อเก็บ 25 ก้อนในช่องเดียว สูตรเริ่มต้น Cost ว่างเพื่อทดลองได้ซ้ำ เลือกแก้ใน Data Asset ได้
- หงายฝ่ามือซ้ายเข้าหาตา 0.2 วินาที เล็งด้วยจุดกึ่งกลางนิ้วโป้ง-ชี้ขวา จีบปล่อยที่ช่องเดิมสวมทันที ลากวางหลังมือหรือช่องเอวได้ สลับคืนวงเดิมไปช่องที่หยิบ ถ้าหลุด tracking ของจากช่องกลับเข้ากระเป๋าเมื่อมีที่ว่าง ปิดกระเป๋าและรอ 0.5 วินาทีก่อนประกบ
- PIE MyTestLevel จำลอง StartPinch/EndPinch และเรียก SpawnCircleSummon โดยตรง ได้แท่น 200x96x33.3 ซม. เสา 50x48x231.25 ซม. ไฟใหญ่ 1 ลูก ไฟสามทิศ 3 ลูกที่ ±16 องศา ทดสอบ tracking หลุดคืนหินครบ 25 ก้อน รอบ -game -nullrhi ล้มตอน Meta XR TrackingData ก่อนถึง test เปลี่ยนเป็น PIE ปกติผ่าน ถอดโค้ดทดสอบชั่วคราว บิลด์โมดูลผ่าน เปิด Editor ซ้ำ ตรวจจำนวนเริ่มต้น [25,3,1,1,1,1] ไม่มี wall ค้าง
- Claude ตรวจการอ่านป้ายและการเลือกด้วยมือจริง การประกบแล้วผลักสองมือใน 2.5 วินาที การเดินและดีดนิ้วร่วมกับกระเป๋า ยังไม่ได้ตรวจ VR จริงหรือ Android package

### 2026-12-22 | Snap arc | Claude review
- Goal: Finger snap emits a moving white-core curved spark before impact. Orange/gold 75%, blue 25% per shot including explosion.
- Files: Plugins/OculusInteractionSamples/Source/OculusInteractionSamples/Private/{IsdkSamplePawnClass.cpp,SnapFireball.h,SnapFireball.cpp}, Content/Gloves/{M_SnapArc,M_SnapFireBlue}.uasset
- Flow: deferred spawn -> EnableSnapArc -> BeginPlay (BlueChance) -> UpdateArc (ArcData RGB = seconds, blue flag, phase). Two crossed noncolliding strips, 285 cm maximum length. Straight camera-forward sweep from fingertip unchanged. Explode on blocking hit only.
- Verified: MetaIsdkSampleEditor Win64 Development module build passed. MyTestLevel reopened, material stats 184/370 pixel instructions.
- Pending VR acceptance: snap while walking, check stereo readability, both colors, hit wall/floor once with matching sound and burst, miss without explosion. PalmThrust and PalmVolley must retain original fireballs. No gameplay balance changes.

### 2026-12-22 | Snap wall destruction and VR hit zones | Claude
- Files under Plugins/OculusInteractionSamples/Source/OculusInteractionSamples: Private/AlchemyWall.{h,cpp}, Private/SnapFireball.cpp, Private/SnapWallTest.cpp, Private/IsdkSamplePawnClass.cpp, Public/IsdkSamplePawnClass.h.
- SnapFireball::Tick calls Explode once (existing colored burst and S_FlameImpact) then Shatter only on bSnapArc hitting AAlchemyWall. 20 physics-only stone pieces per wall, WorldStatic bounce, 2.4 s lifetime. Adjacent walls stay intact.
- UpdateHitZones: local pawn QueryOnly ECC_Visibility, component tags HitHead, HitBody, HitLeftHand, HitRightHand. Hand volumes turn off on tracking loss. Owner excluded from own shot. No health, damage or physical hand blocking.
- Win64 Development module build and Alchemy.Snap.WallImpact automation passed (both wall orientations, palm preservation, 40 simulated pieces total, clear follow-up traces). Pending headset review: check hit tags with external Visibility traces, lost tracking, crouch, walk+snap, debris performance, sound and VFX.

### 2026-12-22 | Fire sentry and hand cover | Claude review
- Paths relative to Plugins/OculusInteractionSamples/Source/OculusInteractionSamples: Private/FireSentry.{h,cpp}, Private/SnapFireball.{h,cpp}, Private/HandCover.h, Private/IsdkSamplePawnClass.cpp, Public/IsdkSamplePawnClass.h, Private/SnapWallTest.cpp.
- UpdateTraining spawns one stationary practice target in MyTestLevel only. 600 cm clear lane, 7 s to first shot, 1 s charge, 3.5 s interval. SetHostile travels 425 cm/s for up to 3 s. First blocking hit only, no splash or wall demolition. TakeDamage 20 per shot, 100 HP, recovery 3 s after KO. No enemy health.
- HandCover::Correction sweeps from eye to ten samples per hand. Corrected root drives glove, wrist IK, inventory, touch and snap. Raw tracking unchanged. Test glove clipping at edges, grasp, clap, wall chaining and grip walking on headset.
- Win64 editor module build and Alchemy.Snap.WallImpact passed (hand sample stop/release both orientations, blocked hostile 100 HP, unblocked 80, min 0, original snap tests). Pending live VR sentry timing, HUD, recovery, hand visuals and performance.

### Wall facing | Claude
- Plugins/OculusInteractionSamples/Source/OculusInteractionSamples/Private/AlchemyWall.{h,cpp}, IsdkSamplePawnClass.cpp, SnapWallTest.cpp
- UpdateAlchemyHands uses PlacementRotation. Floor casts keep the touch anchor and world up, local Y faces back along horizontal headset heading. Near vertical gaze uses headset right. Vertical chains retain surface-normal growth.
- Win64 Editor module build and Alchemy.Snap.WallImpact passed (4 headings x 3 pitches, slope, extensions, cover). Verify off-center reaches with either hand in VR. Automation startup reported OpenXR 1.1 vs loader 1.0.

### Debug height | Claude
- Plugins/OculusInteractionSamples/Source/OculusInteractionSamples/{Public/IsdkSamplePawnClass.h,Private/IsdkSamplePawnClass.cpp,Private/SnapWallTest.cpp}
- UpdateDebugHeight: PageUp/Down +/-5 cm, Shift +/-1 cm, hold repeats after 0.4 s, Home reset. VRHeightOffset signed cm from original position, +/-60 clamp, non-Shipping only. Camera label for 2 s. Saved existing pending MyTestLevel edits before rebuilding.
- Win64 module and Alchemy.Snap.WallImpact passed. Simulated camera verified repeated +15, bounds and reset. Verify key focus, console dispatch, label and tracked hands in VR Preview.

### Wall clearance | Claude
- Plugins/OculusInteractionSamples/Source/OculusInteractionSamples/Private/{AlchemyWall.h,AlchemyWall.cpp,IsdkSamplePawnClass.cpp,SnapWallTest.cpp}
- ClearPlayer reserves scaled half thickness plus 32 cm from eye axis and 27 cm from torso. Floor shifts forward, extension shifts sideways. UpdateAlchemyHands rechecks support on same component before spending resources. Stone ignores Pawn. SweepWalk skips initially penetrating walls only, retaining Visibility for fresh approaches, hands and shots.
- Win64 editor module + Alchemy.Snap.WallImpact passed (near/far placement math, scale, chains, escape sweep, solid approach, fire and hands). Saved pending MyTestLevel edits. Pending VR real tracking, support at edges and moving during growth.

### Snap tolerance and platform eruption | Claude
- Plugins/OculusInteractionSamples/Source/OculusInteractionSamples/Private/{FingerSnapGesture.h,IsdkSamplePawnClass.cpp,AlchemyWall.h,AlchemyWall.cpp,SnapFireball.h,SnapFireball.cpp,SnapWallTest.cpp}. Assets Content/Gloves/{M_PlatformPillar,S_PlatformBoom}.uasset.
- FFingerSnapGesture::Missing retains pose through 150 ms lost samples. Require visible release, normalized gap .30/.35, travel .15, duration .19. Right snap allowed with open pouch except selection, holding, unequip, post-item cooldown. Empty right pinch no longer blocks.
- DA_Platform gets MarkPlatform in SpawnCircleSummon. Player snap or palm fire triggers DetonatePlatform, 8.2 m crossed additive column, 40 rocks and 3 s synthesized boom. Hostile fire does not destroy. Ordinary wall rules unchanged.
- Win64 module build and Alchemy.Snap.WallImpact passed (110 ms dropout, stale rejection, no repeat, open fingers, hostile vs player platform, rock/sheet counts). Pending real headset inventory, snap sensitivity, visual comfort and sound balance.

### 2026-12-23 | Sentry snap combo | Claude
- Plugins/OculusInteractionSamples/Source/OculusInteractionSamples/Private/{FireSentry.h,FireSentry.cpp,SnapFireball.h,SnapFireball.cpp,IsdkSamplePawnClass.cpp,SnapWallTest.cpp}, Content/Gloves/M_SnapImpact.uasset.
- RegisterSnap counts four direct snap hits per sentry, shows READY, fifth defeats it. Misses and palm shots preserve stacks. Camera sight converges fingertip aim on visible sentry only. ImpactFrame uses localized ink and star ring. FinishDelay 95 ms then Erupt(true) with 12.5 m column and pitched boom. Existing training respawn handles new enemy.
- MetaIsdkSampleEditor Development module built, Alchemy.Snap.WallImpact passed including hit counts, miss, delay, defeat and column meshes. Pending real VR brightness, text visibility, sound, pointing and respawn.

### Manny sentry | Claude review
- Plugins/OculusInteractionSamples/Source/OculusInteractionSamples/Private/{FireSentry.h,FireSentry.cpp,VRMannequin.h,VRMannequin.cpp,IsdkSamplePawnClass.cpp,SnapFireball.h,SnapFireball.cpp,SnapWallTest.cpp}
- UpdateTraining grounds Manny at chest pivot +135 cm. UpdateSentry drives procedural stance and burn recoil. Ignite attaches 4 flames to torso/arms for 1.65 s on player fire. Snap hits 1-4 charge, 5 disables capsule and fire AI. After 95 ms LaunchRagdoll transfers bone transforms to PA_Mannequin, launches along horizontal shot plus upward. Cleanup after 4 s then training respawn.
- Win64 Editor module build and Alchemy.Snap.WallImpact passed, including arm motion, flame expiry, charge, delayed physics and pelvis velocity. Pending headset visuals, landing contacts, replay and respawn. Live target uses one capsule.

### Manny fire VFX | Claude
- Content/Gloves/M_SnapNova.uasset and Plugins/OculusInteractionSamples/Source/OculusInteractionSamples/Private/{SnapFireball.h,SnapFireball.cpp,FireSentry.h,FireSentry.cpp,SnapWallTest.cpp}.
- ImpactFrame(...,true) spawns a camera-oriented hot core with curling rim and streaks per player hit on Manny. Color follows orange/ice. Stack scale, final nova at eruption after impact hold. PulseFirelight fades one shadowless light per enemy, including ragdoll. No additional damage or camera motion.
- Win64 Editor module and Alchemy.Snap.WallImpact passed including 6 nova instances and light fade. VR brightness, visual match and performance pending headset review.

### Stylized detonation aftermath | Claude review
- Plugins/OculusInteractionSamples/Source/OculusInteractionSamples/Private/{SnapFireball.h,SnapFireball.cpp,SnapWallTest.cpp}, Content/Gloves/{T_BlastFrames,M_BlastFrames,M_BlastScorch}.uasset. Source Tools/FireFX/{bake.py,T_BlastFrames.png,import_fx.py}.
- SpawnCloud from Explode and Erupt. ABlastCloud turns one collisionless sheet toward viewer, plays 32 explosion + 32 smoke frames with rising embers and blue palette support. 3.8 s lifetime. Static floor within 360 cm receives nonblocking char plane fading at 6-10 s. Ground patch can overhang edges. Existing hit star, nova, pillar and burns retained.
- Win64 module build and Alchemy.Snap.WallImpact passed (incl. scorch ground, no collision). Saved/BlastPreview.gif offline shader approximation. Pending stereo, overdraw, seams near ledges and repeated impact readability.

### Finisher ground wave | Claude
- Plugins/OculusInteractionSamples/Source/OculusInteractionSamples/Private/{FinisherWave.h,FinisherWave.cpp,SnapFireball.cpp,SnapWallTest.cpp}, Content/Gloves/{M_FinisherWave,M_FinisherDust}.uasset, Tools/FireFX/import_wave.py.
- ASnapFireball::Erupt(true) traces static ground within 360 cm. AFinisherWave::Start/Tick project a 5.1 m radial wave and secondary rim over 0.85 s, 12 dust plumes and 24 physics-only chips. No damage or push. Cleanup at 2.8 s. Planar effect follows initial floor normal only, can extend beyond ledges.
- Win64 editor module and Alchemy.Snap.WallImpact passed. Verified ring count/timing, height, debris vectors, collision flags and dust expansion. Check VR performance, visual balance and edges.

### 2026-12-23 | Tunnel mockup map | Claude
- New map Content/Level/TunnelMockup.umap and Content/Tunnel/ (SM_TunnelShell, SM_TunnelDeck, SM_TunnelRailings, SM_TunnelEndGlow, concrete/wood materials and textures, three glow materials). MyTestLevel, C++ and Config untouched.
- 62 m arch, about 6.2 m wide and 4.8 m high from ground, 2.7 m plank deck at Z=0 with railings, warm lamps left, teal right, blue-white far end. All actors tagged TunnelMockup in Outliner folder Tunnel. PlayerStart (100, 0, -28), Z matches MyTestLevel. Global default game mode.
- Checked in offscreen desktop editor: 9 line traces (deck, walls, roof, both ends, railing) hit, three preview renders in Saved/TunnelMockup/. Not run in PIE or on headset.
- Pending: Quest performance and look (9 movable point lights, 4 with shadows), middle section brightness in VR. Not in MapsToCook or DirectoriesToAlwaysCook.

### Three sentries, paired snap, radial knockback | Claude
- Plugins/OculusInteractionSamples/Source/OculusInteractionSamples/{Public/IsdkSamplePawnClass.h,Private/IsdkSamplePawnClass.cpp,Private/FireSentry.h,Private/FireSentry.cpp,Private/FinisherWave.cpp,Private/SnapFireball.h,Private/SnapFireball.cpp,Private/SnapWallTest.cpp}, Content/Gloves/M_GoldFilament.uasset, Tools/FireFX/import_arc.py.
- UpdateTraining caps at three Manny actors (0, +/-21 degrees preferred, staggered 2s initial offsets, 6s per enemy). PendingSnap waits 150ms after immediate audio. Opposite-hand pair launches one right-hand shot and triggers finisher on hit, no stacks required. Left fist walking still blocks left snap. Normal 5 hits unchanged. Single camera-facing gold/blue ribbon.
- AFinisherWave::Tick uses expanding front to 511 cm with 85 cm ground tolerance. KnockAway ignores defeated and does not chain explosions. No cover occlusion for shockwave.
- Win64 Editor module and Alchemy.Snap.WallImpact passed including near/edge/far physics and paired projectile. Pending headset two-hand recognition, latency, spawn positions and visuals.

### 2026-12-23 | FMA underground tunnel map | Claude
- New map Content/Level/FMATunnel.umap and Content/FMATunnel/ (SM_FT_Wall, Floor, Trim, Metal, LanternGlow, Rubble; M_FT_*; T_FT_* 1024). Based on the background in the user's Mustang vs Envy clip. MyTestLevel, TunnelMockup, C++ and Config untouched.
- Nine 8 m modules along X from -800 to 6400, 8 m wide, 6.4 m high, floor at Z=0. Each has two doorway alcoves (local X 600) and two lanterns (local X 200). Rubble at (2620, 275). Actors tagged FMATunnel, Outliner folders per module. PlayerStart (400, 0, -28).
- Checked in offscreen desktop editor: traces for floor, walls, alcoves, roof, module seam, ends and rubble hit; +/-21 degree enemy lines clear at 6 m. Four previews in Saved/FMATunnel/. Not run in PIE or on headset.
- Pending: AIsdkSamplePawnClass::UpdateTraining returns unless the level is named MyTestLevel, so no sentries spawn here. 18 movable shadowless point lights not profiled on Quest. Map and folder not in cook lists.

### Immediate snap and convergence | Claude
- Plugins/OculusInteractionSamples/Source/OculusInteractionSamples/{Public/IsdkSamplePawnClass.h,Private/IsdkSamplePawnClass.cpp,Private/SnapFireball.h,Private/SnapFireball.cpp,Private/FinisherWave.cpp,Private/FireSentry.cpp,Private/SnapWallTest.cpp}, Tools/FireFX/import_{arc,shadow}.py, Content/Gloves/{M_FlashFilament,M_CrossImpact,M_ShadowWave}.uasset.
- LaunchSnap fires at 2700 cm/s immediately. Opposite hand within 150 ms upgrades a live projectile via JoinSnap, 72 ms dual trail convergence then one swept projectile. If first already hit or hand route obstructed fire separately. Local flicker, cross cut, ground darkening on wave, dynamic shadow requested for final sentry light only.
- Existing-material commandlet hit !IsRooted assertion. Recovered by generating distinct assets. Win64 module build and Alchemy.Snap.WallImpact passed incl immediate motion, joining, no third merge, finisher and wave. Verify true headset timing, stereo glare and shadow performance on hardware.

### 2026-12-23 | Sentries in FMATunnel | Claude
- Plugins/OculusInteractionSamples/Source/OculusInteractionSamples/Private/IsdkSamplePawnClass.cpp: UpdateTraining now accepts level names MyTestLevel and FMATunnel.
- Single-file compile passed. Module NOT linked: user's editor was open. Live Coding canceled with LiveCodingLimitError. Pending: close editor, full module build, Alchemy.Snap.WallImpact, confirm spawns in FMATunnel.
- Follow-up: user approved closing the editor. Module built, Alchemy.Snap.WallImpact passed, PIE in FMATunnel spawned three sentries within about 1 s.

### 2026-12-23 | Arm swing walking (replaces left grip stick) | Claude
- Plugins/OculusInteractionSamples/Source/OculusInteractionSamples/{Public/ArmSwing.h,Public/IsdkSamplePawnClass.h,Private/IsdkSamplePawnClass.cpp,Private/ArmSwingTest.cpp}. Supersedes item 6 (UpdateLeftGrip) above.
- FArmSwing::Update reads wrists relative to the head and counts only opposed forward/back strokes (16 cm relative travel or more). First half swing arms, the opposite one starts. 60 to 275 cm/s from swing pace, along head yaw. Coasts 0.35 s when a hand is lost. No fist needed. Paused while palms are together or the pouch is open.
- UpdateArmSwing calls Walk, which keeps the old floor, slope and SweepWalk checks. Left snap now works while walking. Backward and sideways stick walking is gone. M_AlchemyStick.uasset is unused, not deleted.
- Win64 module built. Alchemy.Move.ArmSwing (36/72/120 Hz) and Alchemy.Snap.WallImpact passed. Simulated wrists in PIE walked, stopped and were blocked by a sentry. Pending headset: real tracking at swing ends, comfort, false starts in combat.

### 2026-12-23 | Fire sounds from the Mustang vs Envy clip | Claude
- Content/Gloves/FireSFX/: 14 waves from SourceAudio/FireSFX, ATT_FireBlast, ATT_FireNear, CON_FireBlast, CON_FireLoop (max 5 voices each). Rebuild with Tools/FireFX/import_sfx.py (reimport overwrites asset settings).
- Private/{SnapFireball,FireSentry,IsdkSamplePawnClass}.cpp and headers. Hand snap: original S_FingerSnap / S_FingerSnapFMA, kept at the user's request (SnapSparkOnly unused). No whoosh on snaps (tried, removed at the user's request); other fireballs carry it. Hit: random BlastClip or Medium02. Platform: Heavy01 plus JetRoar. Finisher: MassiveClip. Burning or launched enemy: SizzleSear. Scorch mark: AmbientBurn. Enemy charge: IgniteFlare. Enemy shot: RoarInferno. Pitch varies, except the finisher.
- FireSnapExplosion01-03 imported but unused: they contain a snap, which would double the hand snap. S_FlameImpact and S_PlatformBoom are no longer referenced by this code, not deleted.
- Win64 build, Alchemy.Snap.WallImpact and Alchemy.Move.ArmSwing passed. PIE in FMATunnel showed the effect sounds active at each event. Output was muted during the check. Pending by ear on headset: hand snap trigger, loudness balance, latency.

### 2026-12-23 | Open-then-close grip walking (replaces arm swing) | Claude
- Public/GripStick.h, Private/GripStickTest.cpp, IsdkSamplePawnClass.{h,cpp}. ArmSwing.h and ArmSwingTest.cpp removed; that entry above is superseded.
- Left hand: open (curl >= .86 for .1 s), then fist (< .68 for .12 s, within 1 s of opening). Push the fist forward, back, left or right of where it closed to walk that way. 2.5 cm dead zone, full 275 cm/s at 20 cm, directions within 30 degrees of an axis snap to it. Opening the hand stops. Coasts .2 s when tracking drops. M_AlchemyStick circle is back.
- Reset by clap, pouch, held item and left snap, so each needs a fresh open hand. Left snap is blocked while gripping.
- Win64 build, Alchemy.Move.GripStick and Alchemy.Snap.WallImpact passed. PIE in FMATunnel with simulated wrists walked all four directions, stopped on opening and was blocked by a sentry. Pending headset: real hand tracking feel.

### 2026-12-23 | Reach-and-close walking (replaces the grip stick) | Claude
- Public/FistWalk.h, Private/FistWalkTest.cpp, IsdkSamplePawnClass.{h,cpp}. GripStick files and the circle component removed; the entry above is superseded. The user does not want a joystick or circle.
- Left hand: open, then close within 1 s. Where the wrist is relative to the head when it closes picks forward, back, left or right (FFistWalk::PickSide). Direction locks to the view yaw at that moment. 200 cm/s until the hand opens. No walk when closed near rest or below 62 cm under the eyes. Coasts .3 s when tracking drops.
- Same resets as before: clap, pouch, held item, left snap.
- Win64 build, Alchemy.Move.FistWalk and Alchemy.Snap.WallImpact passed. PIE in FMATunnel with simulated wrists walked all four directions, stopped on opening and was blocked by a sentry. Pending headset: reach thresholds for the real arm length and tracking near the body.

### 2026-12-23 | Thumb-up backward walk, both hands | Claude
- FistWalk.h, FistWalkTest.cpp, IsdkSamplePawnClass.{h,cpp}. Extends the entry above.
- Backward is now open hand, then fingers folded with the thumb up for .2 s (user's reference pose). Pulling the fist to the body no longer walks. Thumb = tip to index knuckle / hand length >= .6 with the thumb pointing up. Ends on opening (curl >= .95) or folding the thumb.
- FistWalks[2]: either hand walks, positions mirrored, one at a time. A walking hand cannot snap, the other can. Any snap needs a fresh open hand before that hand walks.
- Win64 build, Alchemy.Move.FistWalk and Alchemy.Snap.WallImpact passed. PIE in FMATunnel with simulated hands walked every direction with each hand. Pending headset: thumb and curl thresholds are estimates, not measured from tracked hands.

## 2026-12-23 | Wall spike | Claude review
- Goal: clap, separate, touch either bare hand to a vertical level wall. A blue pulse follows the surface, then a stone lance knocks the first sentry struck sideways. Equipped circles, floor, generated walls and no valid path retain prior handling.
- Files under Plugins/OculusInteractionSamples/Source/OculusInteractionSamples/Private/: IsdkSamplePawnClass.cpp (UpdateAlchemyHands consumes bWallReady on successful cast), WallSpike.h/.cpp (AWallSpike::CastFrom and Tick), WallSpikeTest.cpp (FWallSpikeTest).
- Selection: distance plus gaze along the wall, 90–1250 cm run and 55–850 cm depth. Sample every 35 cm. Travel at 1050 cm/s clamped to 0.25–1.2 s, extend in 0.19 s, retract by 1 s. One central swept tip calls AFireSentry::KnockAway. Two side shards are visual only. Uses existing wall sound, materials and ragdoll behavior including sizzle.
- Verified MetaIsdkSampleEditor Win64 Development OculusInteractionSamples build and Alchemy.Wall.Spike (flat wall + FMATunnel static mesh collision at x400 on negative Y side to x1000, no premature damage, positive Y ragdoll velocity, no enemy fallback), Alchemy.Move.FistWalk and Alchemy.Snap.WallImpact.
- Pending VR acceptance: test left/right touches after a clap, visual continuity at alcoves, one strike per clap, and ordinary placement on floors. No asset or map edits.

## 2026-12-23 | Floor eruption and persistent spikes | Claude review
- Supersedes floor fallback and timed retraction in the previous entry. Bare-hand clap + touch level floor (normal Z >= .8) now runs AWallSpike::CastFrom toward a supported sentry, ignoring capsules during ground sampling only. Failed cast retains normal placement. Equipped circles and generated walls keep prior logic.
- Plugins/OculusInteractionSamples/Source/OculusInteractionSamples/Private/WallSpike.cpp: Tick sweeps central tip, floor reach 245 cm. Floor and wall retain three nonblocking meshes until level ends. Clears path, destroys pulse/trail and disables tick after extension. FireSentry.h/.cpp: ELaunch::Floor lifts at 1040 cm/s plus pelvis impulse, Wall launches sideways, Fire retains sizzle.
- WallSpikeTest.cpp: verified Win64 Development module build, Alchemy.Wall.Spike on mock and FMATunnel collision geometry (launch direction, delayed strike, three persistent nonblocking stones), Alchemy.Move.FistWalk and Alchemy.Snap.WallImpact passed. Pending headset gesture and visual check. No map edits.

## 2026-12-23 | Solid and breakable spikes | Claude review
- Supersedes nonblocking spike behavior. Both floor and wall clusters enable query collision on all three cones at full extension (0.19 s). Fist walking sweeps against them while ground lookup skips spikes. Initial overlaps allow escape. Hostile shots are blocked without destroying cover.
- Files in Plugins/OculusInteractionSamples/Source/OculusInteractionSamples/Private/: WallSpike.h/.cpp (Tick, Shatter), AlchemyWall.h/.cpp (SweepWalk, shared CreateDebris and ThrowFragment), IsdkSamplePawnClass.cpp (Walk), SnapFireball.cpp (Tick), WallSpikeTest.cpp.
- Player snap, single or paired, removes the whole cluster in one hit. Existing fire explosion and audio, 10+5+5 physics fragments distributed along the three axes, expire after 2.4 s. Paired shot retains delayed finisher.
- Win64 Development OculusInteractionSamples build passed. Alchemy.Move.FistWalk, Alchemy.Snap.WallImpact and Alchemy.Wall.Spike passed. Mock and FMATunnel geometry checked walking sweep, hostile cover, single wall and paired floor destruction, 20 physics pieces and immediate path clearance. Real headset feel pending.

### 2026-12-23 | Three rings: create, destroy, attack | Claude
- User request. The pouch now holds only DA_RingCreate, DA_RingDestroy, DA_RingAttack (/Game/Inventory). Create is worn at start. PouchSlots is 3. DA_Platform, DA_Pillar, DA_Fire, DA_Volley, DA_Stone, DA_Sulfur are kept but not handed out.
- All rings: clap, separate, touch. Create = AAlchemyWall. Destroy = new AAlchemyBreak: shatters AAlchemyWall and AWallSpike, scenery only gets flash, cracks and chips for 5 s. Real scenery destruction is left for later at the user's request. Attack = AWallSpike::CastFrom, fizzle when no enemy is reachable. Supersedes the bare-hand spike and bare-hand wall: a clap without a ring does nothing.
- Files: InventoryItemDefinition.h (SurfaceBreak, SurfaceSpike), InventoryComponent.{h,cpp}, WristPouch.cpp, IsdkSamplePawnClass.cpp, new AlchemyBreak.{h,cpp}, RingTest.cpp.
- Win64 build and Alchemy.Inventory.Rings, Move.FistWalk, Snap.WallImpact, Wall.Spike passed. PIE in FMATunnel with simulated hands checked all three. Pending headset: swapping rings, sound, feel.

## 2026-12-23 | Spike blast and shrapnel | Claude review
- Plugins/OculusInteractionSamples/Source/OculusInteractionSamples/Private/: SnapFireball.cpp opts into AWallSpike::Shatter(Hit,true) for player snap shots only. WallSpike.h/.cpp adds USpikeBlast on the temporary debris actor. Ring destruction remains non-damaging. Existing paired finisher wave is separate.
- Start launches exposed sentries within 250 cm of impact using KnockAway. Rock speed x1.45. TickComponent after physics sweeps each moving fragment against Visibility, retires on first hit or below 120 cm/s. One hit adds one existing RegisterSnap stack, a hit at READY launches ragdoll. No separate HP pool.
- WallSpikeTest.cpp checks both orientations, close launch and hostile immunity plus controlled shard paths for cover, miss, one hit per chip and cumulative defeat. Win64 Development module built. Alchemy.Inventory.Rings, Move.FistWalk, Snap.WallImpact, Wall.Spike passed including FMATunnel geometry. Pending headset tuning for random fragment distribution.

## 2026-12-23 - Claude Code: sulfur chain blast, wet gloves, tunnel mood, hot gloves
- Pouch now has 4 slots: 3 rings + sulfur (6 lumps, +1 per 8 s while below 6). `UInventoryItemDefinition::bExplosive` marks sulfur.
- `Public/ThrowTracker.h`: releasing an ingredient faster than 150 cm/s throws it (peak hand speed x1.3, max 1500). Rings still just drop.
- `ASnapFireball::DetonateSulfur`: friendly impact within 45 cm, or any `Erupt` within 480 cm, sets off loose lumps. First lump is the giant blue/gold blast. Snap aim assist 6 degrees.
- `Private/GloveFX.*` (component on the pawn): Heat per snap, Wet 3.5 s after water (shaking dries 4x faster). Wet snap = click + steam, no fire. `AIsdkSamplePawnClass::TrySnap` holds the snap logic.
- `Private/WaterLeak.*`, `Private/TunnelMood.*`: 5 leaks and 1 mood actor in FMATunnel, tagged `TunnelFX`. `ATunnelMood::Shake` is called from `Erupt`; no-op in other levels.
- `Private/SoftPuffs.*`: shared pool for smoke, steam and dust planes.
- Assets: `Tools/TunnelFX/import_tunnel_fx.py` (repeatable, editor closed), `SourceAudio/Tunnel/make_tunnel_sfx.py`. M_FlameGlove got Heat/Wet, M_FT_Lantern and M_FT_Halo got Flicker.
- Tests: `Alchemy.Inventory.Throw`, `Alchemy.Tunnel.Effects`; `Alchemy.Inventory.Rings` now expects 4 pouch slots. All 6 Alchemy tests pass; checked in PIE without a headset.
- Not checked: real hands, sound by ear, Quest performance.

## 2026-12-23 | Snap spike chain | Claude review
- Plugins/OculusInteractionSamples/Source/OculusInteractionSamples/Private/WallSpike.h/.cpp: Shatter(Hit,true) calls IgniteNeighbors. Range 350 cm from impact to closest visible solid cone surface, ignoring sentries. ChainDelay arms once for 0.16 s then Tick plays FX, shatters and propagates. Each cluster uses the existing 250 cm blast and damaging chips. No propagation from ring dismantle or hostile shots.
- SnapFireball.h/.cpp: shared PlayExplosion for normal and chained blasts. Snap impact on a spike next to loose sulfur can trigger both. Paired finisher stays on initial shot.
- WallSpikeTest.cpp: five floor clusters with a snap, delayed second and third, a shielded fourth and out-of-range fifth. Win64 Development module build and all 6 Alchemy tests passed. Pending VR timing and performance of dense groups.

## 2026-12-23 | Attack ring ground spike row | Claude review
- Plugins/OculusInteractionSamples/Source/OculusInteractionSamples/Private/WallSpike.h and WallSpike.cpp: AWallSpike::CastFrom creates 1–6 ground sites based on horizontal distance / 205 cm. Intermediate sites follow the validated path and wave timing, skipping positions within 130 cm of the view. One moving trail, increasing heights, terminal 245 cm launch. Wall casts unchanged.
- Each site retains independent cover, shatter, blast and chip damage. IgniteNeighbors uses NextInRow for an early snap while the next site is still growing, subject to the same distance and cover checks.
- WallSpikeTest.cpp checks 6 m gives three sites, staggered emergence, terminal ragdoll, first-site collision, delayed chain through all three, 60 chips and path clearance on synthetic and FMATunnel collision geometry. Win64 Development module build and 6 Alchemy tests passed. Pending headset feel, early shot timing and long-row performance.

## 2026-12-23 | Attack ring wall spike row | Claude review
- Plugins/OculusInteractionSamples/Source/OculusInteractionSamples/Private/WallSpike.cpp: AWallSpike::CastFrom shares the ground row logic with vertical walls. Projected horizontal distance / 205 cm, rounded and clamped 1–6. Re-probe each wall base, extend along wall normal, keep at least 130 cm between intermediate axes and the player. Last lance still hits the target sideways. IgniteNeighbors uses the next strike direction for early snaps.
- Same directory WallSpikeTest.cpp: tested 6 m rows on both surfaces with synthetic and FMATunnel collision geometry. Verified staggered emergence, knockback direction, cover, snap at first site, delayed chain, 60 fragments across three sites, path clearance. Win64 Development module build and 6 Alchemy tests passed. Pending headset check for feel, occlusion and early shot.

## 2026-12-23 | Lantern flicker fix | Claude Code
- User report: no visible flicker on big explosions. Causes: dips were weak and ended while the blast light still covered them; spike blasts never called ATunnelMood::Shake.
- TunnelMood.cpp: dips down to 8 % brightness, about 3.5 s, below three per second (photosensitivity limit, keep it). Flame, halo and light of one lantern dim together.
- SnapFireball.cpp: Shake also on a snap that shatters spikes, and in PlayExplosion without a Shot (chained spikes). SnapFireball.h: forward declaration of UMaterialInstanceDynamic, SnapFireball.cpp: its include (single-file compile failed without them).
- TunnelEffectsTest.cpp now measures the dimming after the blast, the flash rate and the spike chain. All 6 Alchemy tests passed on the 14:49 module; PIE in FMATunnel measured 100 % -> 8 % -> 100 %. The header/include lines came after that module and are only compile-checked.
- Pending: look in the headset.

## 2026-12-23 | Snap Barrage (multi-lock ultimate) | Claude Code
- New Private/SnapBarrage.h/.cpp: FPointPose (index >= 0.88, others <= 0.65, 0.1 s hold), FMarkQueue (FIFO, max 5, 5 s, dwell 0.08 s, sentry stacking 0.32 s), USnapBarrage component on the pawn (aim, 7 degree cone, 1200 cm, line of sight from eye and fingertip, beam, circles, lock sound). Reuses M_GoldFilament, MI_CircleFire, S_CircleEquip; no new assets.
- IsdkSamplePawnClass.h/.cpp: TrySnap -> SnapAtMarks takes one mark per snap. Other hand within 180 ms with marks left fires all of them, 0.03 s apart, at 60 % volume; the last mark on each sentry is a paired finisher, the ones before it are normal hits. With no marks left the second hand uses JoinSnap (150 ms) as before. UpdateBarrage clears marks on pouch open, clap, item held by the pointing hand, KO.
- SnapFireball.h/.cpp: LockOn/FollowMark steer to the mark, extend the range beyond 918 cm and pass through other sentries and items. Walls, spikes and alchemy walls still block. JoinSnap now adds to ExtraFlightTime instead of overwriting it.
- WallSpike.h/.cpp: added read-only IsSolid and GetAxis. No behaviour change.
- Differences from the spec's assumptions: LastLeftCurl is the furthest finger, not all four, so a pointing left hand would have opened the pouch; Tick now holds it shut in that pose. A finished snap looks like pointing, so that hand cannot aim for 0.6 s after a snap.
- Tests: new Private/SnapBarrageTest.cpp, Alchemy.Combat.SnapBarrage. MetaIsdkSampleEditor Win64 Development build succeeded, all 7 Alchemy tests passed. PIE in FMATunnel with simulated hands: 5 marks on two sentries and one sulfur, two-hand snap while facing away, three sentries down.
- Not automated: the pouch and gesture gating inside Pawn Tick needs real hand data; only the pose rules behind it are tested. Pending headset: finger thresholds, aim steadiness, 180 ms window, sound, Quest performance of a full volley.

## 2026-12-23 | Grab and pull locomotion | Claude review
- Reference Movement.mp4 at 5–7 s: open, grip, pull toward body, release and alternate hands. Default Alchemy.GrabPull 1. Set Alchemy.GrabPull 0 in console for original fist walk.
- Plugins/OculusInteractionSamples/Source/OculusInteractionSamples/: Public/FistWalk.h FGrabPull::Update and Combine, Public/IsdkSamplePawnClass.h PullHands and GripRings, Private/IsdkSamplePawnClass.cpp Tick and BeginPlay, Private/FistWalkTest.cpp.
- Raw wrist relative to pawn excludes virtual movement and hand collision offsets. Ground plane opposite pull, 3 cm margin, gain 7, 520 cm/s cap. Either hand, strongest step wins. Open to release, tracking loss cancels, MI_CircleGeneric shows grip. Free hand keeps snap input. Reuses Walk collision. Legacy UpdateFistWalk remains available.
- Win64 Development build and 8 Alchemy tests passed. Alchemy.Move.GrabPull covers 36/72/120 Hz, 25 cm over 0.5 s yields 154 cm, diagonal and cardinal directions, no doubling, no drift, tracking loss. Pending headset validation of grip threshold, grip ring, free-hand snap, clap, pouch and speed.

## 2026-12-23 | Snap Barrage marks survive the pouch | Claude Code
- User request, replaces the earlier rule that the pouch and a held item clear the marks. IsdkSamplePawnClass.cpp UpdateBarrage: an open pouch stops aiming on both hands and holds the 5 s countdown at full; it runs again when the pouch closes. Holding an item no longer clears marks, the countdown keeps running. Clap and KO still clear.
- SnapBarrage.h/.cpp: FMarkQueue::Refresh, USnapBarrage::StopAiming. IsdkSamplePawnClass.h: friend class FSnapBarrageTest so the test can open the pouch.
- SnapBarrageTest.cpp covers the pouch pause. Win64 Development build and all 8 Alchemy tests passed (includes Grab and pull). Pending headset check.

## 2026-12-23 | Rectangular stone wave | Claude review
- Reference AlphonsePilla.mp4 0.7–2.3 s. Attack ring ground and wall casts now use three staggered flat-topped stone blocks per site. AWallSpike name retained for targeting, chain and ring compatibility.
- Plugins/OculusInteractionSamples/Source/OculusInteractionSamples/Private/WallSpike.h/.cpp: CastFrom sets PillarPitch from spacing. Tick aligns boxes with travel, raises rear/main/front in 0.19 s, moves crest onto top and animates two blue edge filaments. Main strike uses oriented box sweep, all three block when raised. Shatter distributes debris without taper. Same 20 chips per group.
- WallSpikeTest.cpp checks cube meshes, aligned tops and spacing on both surfaces. MetaIsdkSampleEditor Win64 Development module built. All eight Alchemy tests passed including FMATunnel collision, chain and SnapBarrage. Visual timing and brightness in headset still pending.

## 2026-12-23 | Pillar emergence effects | Claude review
- Plugins/OculusInteractionSamples/Source/OculusInteractionSamples/Private/PillarBurst.h/.cpp, WallSpike.h/.cpp, WallSpikeTest.cpp. APillarBurst::Emit on rear/main/front at 0/35/70 ms via RiseBeats. Each slab emits two FSoftPuffs and four physics-only stone chips, temporary actor lifetime 1.45 s. No USpikeBlast damage on emergence. Spatial mono crunch, pitch variation and heavier terminal hit layered with S_WallRise.
- Original generated impact edited for mono, onset and gain in SourceAudio/Pillar/S_PillarBurst.wav. Tools/PillarFX/import_pillar.py imports Content/Gloves/S_PillarBurst.uasset. Win64 Development module built and all 8 Alchemy tests passed including grouped FX counts, audio assets, no query collision. Pending headset mix, visuals and performance.
- Research only, no inventory or input changes authorized. handtrackingchanging.mp4 shows two-finger poses and wrist color feedback at 3–5 s and 15–18 s, cross-hand interaction at 27–31 s. Idea for later evaluation: gate fast gesture selection behind clap, show wrist preview, keep physical pouch for consumables. Do not implement until requested.

## 2026-12-23 | Gesture casting replaces ring selection | Claude review
- User authorized gesture casting. Plugins/OculusInteractionSamples/Source/OculusInteractionSamples/Private/GestureCasting.cpp implements ReadPose, ProcessCasting, InitCastRings, ShowCast, RaiseCover, EndCast. Public/IsdkSamplePawnClass.h and Private/IsdkSamplePawnClass.cpp feed tracked joints, gate competing gestures and load sulfur only. Private/InventoryComponent.cpp sets one pouch slot, retaining quick slots. Old ring assets retained. Blueprint UpdateAlchemyHands lacks ring/pinky data so treats its manual samples as open palms.
- Clap then separate, 4 seconds to cast. Each hand previews its own stable pose after 55 ms. Open = cyan wall, index+middle only = purple pillar wave, fist = red break, two open hands near floor = gold. Floor waits 150 ms for the second palm. Large wall scale 2 x 1.5 x 1.35. Grip locomotion, aiming, snap and new inventory pinches pause while armed. Default sulfur 6, one restored every 8 s below stock.
- Private/RingTest.cpp checks inputs, dynamic material colors on both hands, single and paired coverage, one cast per clap, attack, destruction, timeout, pouch gate and sulfur refill. Win64 Development OculusInteractionSamples build, all 8 Alchemy tests passed. Pending headset tuning for gesture thresholds, contact timing and circle visibility.

## 2026-12-23 | Two-finger lock to fist strike | Claude review
- Plugins/OculusInteractionSamples/Source/OculusInteractionSamples/Public/IsdkSamplePawnClass.h, Private/GestureCasting.cpp, Private/IsdkSamplePawnClass.cpp, Private/RingTest.cpp.
- Hold the two-finger pose for .20 s after clap separation to set AttackHand and pulse the violet circle with an equip cue. Same-hand fist contact triggers AWallSpike::CastFrom with the knuckle sweep. Direct two-finger contact and unprimed red fist remain. Off-hand touches cannot consume a lock. Repeat claps refresh the four-second timer and preserve AttackHand. A successful free-hand snap while locked interrupts casting and fires. Timeout clears lock.
- Win64 Development module build and all eight Alchemy automation tests passed. Rings tests cover both hands locking, tracking gap, repeated claps, violet fist, single wall wave hit without break and timeout. Check actual headset timing and off-hand snap interruption in FMATunnel.

## 2026-12-23 | Normal snap hit: fire from the ground | Claude Code
- User request with reference FlameSnapSlow.mp4 0-8 s: a normal hit on a body should be violent, rise from the floor and not look like a bomb, but stay below the finisher.
- New Private/GroundFire.h/.cpp (AGroundFire::Raise): two upright flame sheets around the body (4.5 m and 2.6 m at power 1), 1.5 s, point light 15000 lm without shadows, smoke ring of 16 FSoftPuffs, S_FireJetRoarLoop fading. One fire per spot; a new hit replaces the old one. New Content/Gloves/M_GroundFire.uasset, source Tools/FireFX/import_ground_fire.py.
- SnapFireball.cpp: an unpaired, non-final hit on AFireSentry uses it instead of ABlastCloud, M_SnapNova and the burst sprite. Applies to palm fire and single barrage shots too. Finisher, sulfur, walls, spikes and platforms unchanged. Scorch code moved to the static ABlastCloud::MarkFloor.
- SnapWallTest.cpp: only the finisher shows a nova (was one per hit); checks fire at the feet, sheets on the floor, no collision, size and light below the finisher, one fire for quick hits. Win64 Development build and all 8 Alchemy tests passed; pictures compared with the clip in FMATunnel PIE.
- Pending headset: brightness at close range, loudness of the roar, Quest performance.

## 2026-12-23 | Shared gesture lock | Claude review
- Plugins/OculusInteractionSamples/Source/OculusInteractionSamples/ Public/IsdkSamplePawnClass.h and Private/IsdkSamplePawnClass.cpp feed FCastHand.PalmNormal and protect SelectorHand from snap interrupts. A successful free-hand snap can still cancel.
- Private/GestureCasting.cpp ProcessCasting, ShowCast, EndCast use one LockedPower for both rings. After clap hold V or fist 0.20 s (purple attack or red break), palm forward/down 0.35 s (blue cover), or both palms down 0.25 s (gold wide cover). Either hand may release with open palm, fist or V. Gold needs floor. Attack uses level geometry. Repeat clap refreshes, timeout 4 s. Quick casts retained.
- Private/RingTest.cpp covers cross-hand casts, single palm gold, lock persistence, wave hits and timeout. Win64 Development editor module built, Alchemy.* 8/8 passed.
- Headset QA pending in FMATunnel. Check left V to right palm wall attack and reverse, passive palm or fist selection after clap, snap interrupts, and thresholds. No inventory or map edits required.

## 2026-12-23 | Big blast: impact frame, white-out, view shake | Claude Code
- User request with reference FlameSnapSlow.mp4 12-15 s: big explosions should flash hard, have an impact frame that affects the player's camera, and shake it.
- New Private/BigBlast.h/.cpp. ABigBlast: 0.125 s fire spiral, 0.075 s dark two-ink frame with speed lines, white sphere that tears into fire, 110000 lm light. Veil is a no-depth-test sphere around the eyes, so it works in stereo and without mobile HDR (no post process). UBlastShake is a UCameraModifier, 0.5 s, at most 4 cm, no rotation in a headset; pawn and hands do not move.
- Photosensitivity: one flash per 1.1 s at most (ABigBlast::MinGap, keep it); further big blasts in that time use the old nova. Alchemy.BlastFlash and Alchemy.BlastShake (0 to 1) scale the effects. Both fade with distance, 5 to 25 m.
- SnapFireball.h/.cpp: BeginFinish for the fifth hit and two-hand snaps. Eruption now follows 0.2 s after impact (was 0.095) and removes leftover AGroundFire at the target. The giant blast of a sulfur chain uses it too, dark frame first. Sound, ragdoll, shockwave, debris unchanged.
- New Content/Gloves/M_BigBlast.uasset, M_BlastVeil.uasset, source Tools/FireFX/import_big_blast.py.
- SnapWallTest.cpp: one big blast per finisher, dark then bright then gone, no second flash, shake bounded and back to zero. Win64 Development build and all 8 Alchemy tests passed; pictures compared with the clip in FMATunnel PIE, view offset measured up to 2.6 cm.
- Pending headset: whether the shake reaches the HMD view and feels fine, flash comfort, Quest performance (large overdraw for about 1 s).

## Gesture unlock / cancel proposal | design only, pending playtest
- Plugins/OculusInteractionSamples/Source/OculusInteractionSamples/Private/GestureCasting.cpp (ReadPose, ProcessCasting, EndCast), Public/IsdkSamplePawnClass.h (FCastHand, PointHold, LockedPower), Private/RingTest.cpp.
- Detect index alone extended, other three curled, explicitly separate from None / missing tracking. Either hand points for 0.15 s to clear LockedPower, SelectorHand, pending contacts and pose timers, retain bWallReady and refresh CastTime once. Show white rings. Keep pointing with same hand to 0.45 s total for EndCast even if initially unlocked.
- Suppress casting during point, require a fresh selection after unlock so a resting palm cannot take over. Do not accumulate across lost tracking or different hands. Check snap arbitration in Private/IsdkSamplePawnClass.cpp. Keep ordinary cross-hand casts, re-clap refresh, inventory, locomotion and 4 s fallback.
- Acceptance: purple to red without clap, cancel gold without spawn, no short accidental unlock during fist transition, movement back after cancel.

## 2026-12-23 | Index unlock and cancel implemented | Claude review
- Root Plugins/OculusInteractionSamples/Source/OculusInteractionSamples/. Public/IsdkSamplePawnClass.h, Private/IsdkSamplePawnClass.cpp and Private/GestureCasting.cpp. ReadPose detects index alone. ProcessCasting uses PointHold per hand while armed. UnlockAt 0.15 s clears buffered touches and lock via ResetSelection, keeps the clap and refreshes timeout. Change pose before 0.45 s to reselect. CancelAt 0.45 s total calls EndCast. Release index before barrage aiming. RestingPose prevents stale signs immediately relocking.
- ShowCast shrinks white circles. InitCastRings loads S_CircleEquip and S_CircleFizzle, pitched for unlock and cancel. Private/GloveFX.h/.cpp DissolveRing emits 9 light motes per tracked palm from the existing pool. Private/WaterLeak.cpp leaves Drips unassigned and inactive, assets retained, wetness unchanged.
- Private/RingTest.cpp and Private/TunnelEffectsTest.cpp. Win64 Development MetaIsdkSampleEditor module succeeded, all 8 Alchemy tests passed on FMATunnel (-nosound, asset loads checked). Pending VR QA for timing, actual mix, grab and snap transitions, and release before aiming again.

## 2026-12-24 | Codex | Started FMATunnel counter, rush, pillar and airborne snap combo.
- Completed in Plugins/OculusInteractionSamples/Source/OculusInteractionSamples. IsdkSamplePawnClass, FireSentry, VRMannequin, AlchemyWall, AlchemyBreak, GestureCasting, WallSpike, SnapFireball, RingTest. FMATunnel volley at 3 s + .22 s per shooter. Owned cover blocks an actual shot, red ring for 3 s, fist returns five swept stones. First kill triggers a runner and 4.5 s for a two-finger .2 s lock without clapping. Punch side surface, snap during 1.65 s lift. Other enemies keep normal pillar KO. Counter mechanics also available in MyTestLevel, which keeps original stagger.
- D:/UE_5.8 Win64 Development editor module built with Editor closed. All 8 Alchemy tests passed with FMATunnel loaded, -nullrhi -nosound. Rings includes synthetic one-clap combo, movement, wall probe, gaze assist and single snap. See Saved/Logs/ComboQA.log. Pending headset check for actual timing, comfort, hand tracking, visuals and audio. No map assets modified.

## 2026-12-24 | Codex | Started FMATunnel waves, results and restart.
- Completed FMATunnel-only waves. Private/TunnelWaves.cpp and TunnelWavesTest.cpp, IsdkSamplePawnClass.cpp/.h, GestureCasting.cpp, FireSentry.cpp/.h, SnapFireball.h. Wait 5 s to move near either wall, face down tunnel. Three groups of three, first shot 4/3/2.2 s, spacing .42/.28/.18 s, repeats 8/7/6 s. Four second breaks, HP carries. No mid-wave refill or KO respawn in FMATunnel. On victory or defeat spread hands >20 cm then hold together <12 cm for 1.2 s or press R. Restart in place at 100 HP with sulfur replenished, two seconds to first group.
- Win64 Development editor module built. All 9 Alchemy tests passed with FMATunnel -nullrhi -nosound, Saved/Logs/WavesQA.log. TunnelWaves covers blocked formation, cadence, runner, no refill, damage gating, breaks, outcomes, tracking gap, replay after win and loss, formation on copied map collision at centre and both sides. Pending live VR QA including pacing, HUD readability and gesture reliability. No map changes.

## 2026-12-24 | Codex | Return FMATunnel to continuous combat by default. Keep waves opt-in for later.
- User wants combat feel first. Continuous practice is the FMATunnel default. Alchemy.TunnelWaves defaults to 0, opt in with 1 before play only. IsdkSamplePawnClass.cpp/.h and TunnelWavesTest.cpp. Three replenishing targets, opening volley at 3 s spaced .22 s, repeat 6 s. Other shooters give the runner space. Recover at 3 s after KO. Editor module built, 9/9 tests passed including default practice, replacement and auto recovery. Saved/Logs/PracticeQA.log, -nullrhi -nosound. Hand feel still needs headset testing.

## 2026-12-24 | Codex | Started directional wall punch, debris and enemy impact.
- Directional punch implemented in GestureCasting.cpp and IsdkSamplePawnClass.h/.cpp. Successive closed-fist samples relative to pawn, ignore tracking gaps, minimum speed 85 cm/s and inward component 55 cm/s. Unarmed punches work on raised owned cover. Charged gentle fist retains return-to-shooter. AlchemyBreak and AlchemyWall launch seven swept stones and physics debris along fist, first sentry hit triggers rush. FireSentry punch impulse drives torso and chest, PillarBurst reuses S_PillarBurst with short dust bursts on both contacts. No camera displacement.
- Editor module Win64 Development succeeded. All 10 Alchemy tests passed, Saved/Logs/WallPunchQA.log. WallPunchTest.cpp compares simulated 110 and 320 cm/s, both hands, left/right launches, tracking gap, movement, off-axis victim, dust counts and pelvis velocity. FMATunnel -nullrhi -nosound, visual and sound mix and real tracking feel pending headset.

## 2026-12-24 | Codex | Started local punch hit stop. One-time commit and push requested.
- AlchemyBreak.cpp/.h, AlchemyWall.cpp/.h, WallPunchTest.cpp. Directional fist contact holds the glyph and solid slab for 45-85 ms by punch strength, then releases stone spray, debris and dust along the captured vector. No world time scaling, ordinary dismantles and gentle counters remain immediate. Win64 Development editor module succeeded. Alchemy 10/10 passed on FMATunnel with -nullrhi -nosound, Saved/Logs/HitStopQA.log. Verified hold duration, collision, repeat suppression and residual frame movement. VR feel and sound timing pending.

## 2026-12-24 | Codex | Started stone victim hit stop and physical wall impact FX.
- FireSentry.cpp/.h, AlchemyBreak.cpp/.h, PillarBurst.cpp/.h, WallPunchTest.cpp. Stone spray and gentle counter hits hold a flinch for 65-105 ms before physics launch. Preserve forward wall trajectories or assist by 24 degrees toward nearby static walls in clear lanes. First vertical static wall physics hit within 1.25 s triggers a temporary instanced crack fan, 8 dust puffs and 14 chips. No world time change. Win64 Development editor module built. 11/11 Alchemy tests passed in FMATunnel -nullrhi -nosound (Saved/Logs/SlamQA.log). StoneSlam uses real Chaos in a separate test world across 40 engine frames. Visuals, audio and Quest performance pending headset QA.

## 2026-12-24 | Codex | Started body-shaped tunnel wall dent, impact hold and drop.
- Completed temporary body-shaped wall dent. FireSentry captures the impact pose, aligns the trunk, pins for .78-.93 s including .22 s slip, and restores Chaos gravity. AlchemyBreak swaps only the visual layer for 5 s on SM_FT_Wall sections and seams. SM_FT_WallDent and M_FT_WallDent built by Tools/TunnelFX/build_dent.py, 11 projected joints drive 22-32 cm displacement. Original collision remains. Updated chips, pose depth and automatic restoration.
- Win64 Development editor module built, all 11 Alchemy tests passed on FMATunnel (-RenderOffscreen -nosound -SlamCapture). Saved/Logs/DentQA.log and Saved/Slam58.png, Saved/Slam105.png. StoneSlam uses the real tunnel panel in an isolated physics world. Headset visuals, audio and mobile performance still pending. User requested commit and push.

## 2026-12-24 | Separate walking from the punching hand
- Plugins/OculusInteractionSamples/Source/OculusInteractionSamples/Private/IsdkSamplePawnClass.cpp and Public/FistWalk.h. Alchemy.MoveHand defaults to 1 (left only), 0 disables hand movement, 2 right only, 3 both. Applies live to GrabPull and UpdateFistWalk. Disabled hands clear old grips before snap arbitration. Combat stays available on both hands. Use the non-walking hand to punch.
- Private/FistWalkTest.cpp checks forward and return strokes for both hands across four modes. Win64 Development build succeeded, 11/11 Alchemy tests passed on FMATunnel. Pending headset check of left pull while right punches and live switching.

## 2026-12-24 | Backlog only — two-hand spell combinations
- User wants to explore combining different left/right poses after a clap to expand the spell set. Consider replacing the single-hand shared lock. Do not remove it in the Stone Prison iteration. Future design should address mirrored pairs, feedback on both rings, unlock/cancel, and avoiding interference with movement and snaps.

## 2026-12-24 | Stone Prison implemented
- Plugins/OculusInteractionSamples/Source/OculusInteractionSamples. Public/IsdkSamplePawnClass.h and Private/GestureCasting.cpp ReadPose, ProcessCasting and TryCounter. Clap then index + middle + ring extended, little finger folded, thumb free, hold 0.20 s. Green shared lock. Either hand touches floor. Same point unlock / cancel. Two-hand pose composition remains backlog only.
- Private/WallSpike.h/.cpp CastFrom uses a single floor pulse with no row for prison. Private/StonePrison.h/.cpp Capture, Tick, Shatter. Eight slabs, green seal, dust, existing stone audio, 12 s including release. FireSentry.h/.cpp suspends attacks/rush, struggling pose. SnapFireball.cpp handles visible head or shell snaps, fragments, explosion and ragdoll. Directional punch uses existing ELaunch::Punch then real static wall impact for pin. Aim toward a nearby side wall. IsdkSamplePawnClass.cpp, AlchemyWall.cpp and TunnelWaves.cpp cover aim, movement and reset.
- Win64 Development MetaIsdkSampleEditor built. 12/12 Alchemy tests passed (-nosound). RingTest.cpp covers pose, cross-hand cast, capture, timeout, shell/head hits and punch. WallPunchTest.cpp Alchemy.Combat.PrisonSlam exercises live Chaos and SM_FT_Wall panel dent, pose and release. Pending headset check of three fingers, right fist timing, VFX and sound. No commit.

## 2026-12-24 | Two-hand combination casting replaces shared lock
- Plugins/OculusInteractionSamples/Source/OculusInteractionSamples/Public/AlchemyRecipe.h holds the mirrored recipe table and FAlchemyCombination. Private/GestureCasting.cpp ProcessCasting, ShowCombination, ExecuteRecipe. Clap, present two signs for 0.10 s, either hand touches. A stationary change updates the recipe. Approach near a surface preserves the last stable pair for up to 0.40 s, missing hand tolerance 0.25 s. Point 0.35 s cancels. Five second timeout. No one-hand selection or unlock step. Snaps resume after spending or cancelling. A successful counter grants 4.5 s to use the palm + V follow-up without clapping.
- Palm+palm Great Wall gold (floor, double width, no charge). Palm+fist Counter Wall blue (floor or wall, takes enemy shot then fist to return). Palm+V Stone Wave purple (floor or wall). Palm+three Stone Prison green (floor). Fist+fist Earthquake orange (floor, local radial knockback, cover check). V+V Stone Forest pink (floor, up to 9 chainable cones ahead). No changes to movement bindings, sulfur inventory or map.
- Inner pose rings, rotating outer seal, dual M_FlashFilament links, recipe name and contact projection. Private/RingTest.cpp has Alchemy.Casting.Combinations and updated Alchemy.Inventory.Rings. -RecipeCapture for isolated Saved/Combination.png. Review real tracking, text readability, VFX brightness and frame cost on headset. Existing console Alchemy.MoveHand 1 left walk, 0 disables for testing.
- Win64 Development MetaIsdkSampleEditor succeeded. Alchemy.* 13/13 passed with -RenderOffscreen -nosound -RecipeCapture on FMATunnel. Visually checked isolated Stone Wave capture. Headset validation pending.

## 2026-12-24 | Snap blasts redrawn after "Mustang Vs Envy.mp4", varied and longer | Claude Code
- User request: normal snap like the clip at 15-23 s, final or two-hand blast like 26-31 s. Explosions must not repeat and must last longer, the big one most of all.
- Normal hit, Private/GroundFire.h/.cpp and M_GroundFire. Six drawn looks (tower, body with beam, fork with cracks, round bulbs, crescents, floor roll). DealLook shuffles them, never the same twice in a row, seeds and mirroring differ each time. 3 s of fire (was 1.5), fresh balls keep breaking through, smoke after. A hit on a burning target shows the older fire behind (Heap). Snaps on floor or walls up to 1.7 m above ground use it too, higher ones keep ABlastCloud.
- Big blast, Private/BigBlast.h/.cpp, M_BigBlast, M_BlastVeil, new M_CurlSmoke. After the boom: petals and three different blasts to 1.4 s, whirl, dome, second dark frame at PillarAt 2.15 s, pillar of fire to 2.9 s, six curling smoke banks and embers to 6.5 s. It adds a pillar sound, a roar and a weaker second shake. With it SnapFireball Erupt skips the old cloud, sprites and crossed column (bDrawn). Fallback nova path keeps them. Damage, wave, debris and ragdoll timing unchanged.
- Photosensitivity: both flashes of one blast are 2.15 s apart. Raise returns null within MinGap of either, and a new blast calms the pending second flash of older ones. Keep this.
- Shader source Tools/FireFX/toon_fire.py (shared), import_ground_fire.py, import_big_blast.py. Keep [loop] and [branch] there, FXC takes minutes without them.
- Tests in SnapWallTest.cpp updated for looks, light stages, smoke and no flash after the pillar. Built and tested in a separate copy while the editor was open: 13/13 Alchemy tests, pictures compared with the clip in FMATunnel PIE. Frame time with an extra 4128x2208 capture on RTX 4060: idle 11.7 ms, normal hits 13.6, big blast 17 to 19 for 2 s, pillar and smoke 14 to 15.
- DONE 17:07: the three materials were copied from the tested copy, MetaIsdkSampleEditor built (Succeeded), 13/13 Alchemy tests and play captures passed on this tree, editor reopened on FMATunnel. To rebuild only this plugin add -Module=OculusInteractionSamples. A full target build after module-only builds recompiled MetaXR and EngineWire too and took 20 minutes. Headset look, comfort and Quest performance not checked.

## 2026-12-24 | Big blast: spiral removed, pillar is one swell instead of a second explosion | Claude Code
- User request: cut the spiral frames. Keep the pillar but make it smooth, not like another explosion.
- M_BigBlast (Tools/FireFX/import_big_blast.py): whirl, white dome and second dark frame removed. The wind-up spiral before the boom is now straight streaks. From Pillar (1.75 s) the last fire is drawn into a rolling column that grows for 1 s, thins and breaks into tongues by 4 s.
- M_BlastVeil: flash at the pillar removed. M_CurlSmoke: lit a little longer.
- BigBlast.h/.cpp: PillarAt 1.75, FireSeconds 4. Second shake and explosion sound removed, S_FireJetRoarLoop fades in with the column. Smoke starts .55 s after it. Calm() removed, there is only one flash per blast now. MinGap still guards new blasts. This replaces the pillar notes in the entry above.
- SnapWallTest.cpp: light must not die before the column nor jump while it grows.
- Module built, 13/13 Alchemy tests, captures compared, editor reopened on FMATunnel. Frame time with an extra 4128x2208 capture on RTX 4060: idle 9.6 ms, column 11.8. Headset look, sound by ear and Quest performance not checked.

## 2026-12-24 | Casting rings changed too fast: signs are held before they count | Claude Code
- User request. Causes: ring colour used the raw pose of every frame, a pair counted after 0.10 s so signs passed on the way became recipes, both palms are open after a clap so GREAT WALL appeared at once, one frame of Point wiped the recipe.
- Public/AlchemyRecipe.h: new FSteadySign per hand (0.15 s to settle, 0.3 s of lost tracking / None / Point tolerated). FAlchemyCombination holds First 0.15 s, Change 0.30 s, Palms (Great Wall) 0.45 s, after the signs settled. Old rings stay until the new pair is certain. Reach grace, tracking grace and 5 s timeout unchanged.
- Private/GestureCasting.cpp: ReadPose(Fingers, Held) loosens limits by 0.07 for the held sign. Point counts as cancel from 0.15 s, still completes at 0.35 s. Console `Alchemy.RingHold` (default 1, 0.25-3) scales the hold times live. Punches still use the raw fist, no added delay.
- Private/RingTest.cpp holds signs over real frames and checks passing signs, jitter, clap and short point. Pending headset: does 0.45 s for a changed recipe feel right.

## 2026-12-25 | Preserve mixed recipe on floor reach
- Plugins/OculusInteractionSamples/Source/OculusInteractionSamples/Public/AlchemyRecipe.h and IsdkSamplePawnClass.h, Private/GestureCasting.cpp. FAlchemyFloorReach stores the height of each palm at confirmation. ProcessCasting checks for ~10 cm of descending movement over a floor. Hold the stable recipe and both ring colors for up to 1.8 seconds, even if the other hand disappears. A 14 cm lift or return near starting height exits early. Contact still requires tracking. Existing 5 s cast deadline, pointing cancel, two-hand recipe timing and wall reach remain.
- Console Alchemy.FloorReach 1.8 adjusts seconds live (0 to disable, max 4). Alchemy.RingHold remains separate.
- Private/RingTest.cpp exercises 1.6 s descent and opening a fist on either side, missing partner, lift and change, expiry and cancel. Win64 Development editor built, 13/13 Alchemy tests passed in FMATunnel. Pending actual headset reach timing.

## 2026-12-25 | Preserve mixed recipe on wall reach
- Plugins/OculusInteractionSamples/Source/OculusInteractionSamples/Public/AlchemyRecipe.h and IsdkSamplePawnClass.h, Private/GestureCasting.cpp. ProcessCasting uses FAlchemySurfaceReach for floor and wall. Either palm approaching a valid wall by 10 cm with a wall within 110 cm holds the confirmed pair and ring colors for CounterWall or StoneWave. Retract 14 cm or return within 4 cm of baseline to reselect. Point cancel and overall cast deadline still apply.
- Alchemy.WallReach 1.8 sets seconds independently of Alchemy.FloorReach (0 disables extended wall hold, max 4).
- Private/RingTest.cpp covers withdrawal, opening hand, missing partner and 1.4 s approach followed by StoneWave contact. Win64 Development OculusInteractionSamples built, Alchemy 13/13 passed. Verify timing on headset in FMATunnel.

## 2026-12-25 | Fire repainted: masses and bleeding light instead of contour lines | Claude Code
- User was still not happy with the fire next to "Mustang Vs Envy.mp4". Measured against the clip: 3-5 % of the clip's bright fire lies on a hard line, ours had 8-26 % (every puff had its own rim, which read as marble or fried egg). The clip also has light bleeding over every edge, one white mass with a red-orange body below it, a dark room, enemies as silhouettes and drawings held on twos.
- Tools/FireFX/toon_fire.py: new FToon (Ball unions with scalloped rims, Bleed, Ramp, Curl) and soften() (DepthFade, so sheets fade into floor and walls). import_ground_fire.py, import_big_blast.py redrawn, 24 then 12 drawings a second. Column is a smooth beam that thins out. New import_snap_fire.py repaints M_SnapFire and M_SnapFireBlue (enemy fireballs, burning bodies); shapes unchanged. No spirals or rings: the user dislikes them.
- GroundFire.cpp: glow 9500 lm (was 17500), behind the body. BigBlast.cpp: steady light .122 (was .17). SnapWallTest.cpp light floor scaled the same way (5400).
- Built on top of the floor and wall reach work, tested together. Frame time with an extra 4128x2208 capture is the same as with the old fire. Headset look, Quest (DepthFade without mobile HDR) not checked.

## 2026-12-25 | Ring glow during reach
- Plugins/OculusInteractionSamples/Source/OculusInteractionSamples/Private/GestureCasting.cpp, ShowCombination. ReachGlow uses SurfaceReach.Elapsed for a 0.22 s highlight then steady inner +1.15 and outer +1.9 Glow while a recipe is held on floor or wall reach. Preserves existing colors, cancel and casting timing.
- Private/RingTest.cpp checks both hands on floor and wall, expiry and withdrawal. Win64 Development OculusInteractionSamples built. Alchemy 13/13 passed. Check perceived brightness in FMATunnel VR Preview.

## 2026-12-25 | Fire moves on every frame | Claude Code
- User: the blast frame rate is too low. Cause was the held drawings (24 then 12 a second) from the repaint above. M_GroundFire, M_BigBlast, M_CurlSmoke now use continuous time, M_SnapFire and M_SnapFireBlue too (were 24 a second). Do not bring held drawings back.
- Also smoothed what the holds had hidden: the red dome that vanished in one frame as the star ends, small white leftovers popping, tone and shadow jumping between the three bursts of the big blast. Fewer sparks, early out at empty sheet corners.
- Materials and Tools/FireFX only, no C++. 13/13 Alchemy tests in the real project. Big blast still costs 4-5 ms more than idle with an extra 4128x2208 capture on an RTX 4060, same as before. Headset frame rate not checked.

## 2026-12-25 | Reach confirmation and fade
- Plugins/OculusInteractionSamples/Source/OculusInteractionSamples/Private/GestureCasting.cpp and Public/IsdkSamplePawnClass.h. ProcessCasting plays Content/Inventory/S_ReachSeal.uasset once via PlaySound2D on entry into a confirmed floor or wall reach. ShowCombination fades the added glow to baseline over the last 35% capped at 0.5 s, using the earlier of the surface timeout and the 5 s cast deadline.
- Private/RingTest.cpp verifies asset loading and partial glow on both surfaces before timeout. Win64 Development module built, Alchemy 13/13 passed with -nosound. Check cue level and timing during VR Preview in FMATunnel.

## 2026-12-25 | Complete the ten two-hand recipes
- Plugins/OculusInteractionSamples/Source/OculusInteractionSamples/Public/AlchemyRecipe.h Resolve and Private/GestureCasting.cpp ExecuteRecipe. Four new mirrored floor-only pairs. Fist + V = cyan Stone Spear, fist + three = amber Stone Golem, V + three = crimson Stone Guillotine, three + three = lime Grand Prison. Clap, hold signs, face a standing enemy and touch floor with either hand.
- Private/StoneTechnique.h and .cpp CastAt, Build, Strike, Tick. Forward target assist within 12.5 m of touch, line-of-sight and grounded checks. Spear pierces aligned targets until cover, segmented fist launches upwards, paired slabs converge on the target, group seals capture up to five with AStonePrison. Animated sigils, procedural stone meshes and dust. Reuses S_WallRise, S_PillarBurst and S_AlchemyClap with per-spell timing and pitches. Private/TunnelWaves.cpp ClearWave removes owned transient strikes.
- Private/RingTest.cpp checks 10 mirrored formulas, actual floor casts, audio asset presence, lined-up and rear enemies and effect cleanup. Win64 Development module built, Alchemy 13/13 passed (-nosound). Pending headset review of VFX, cue mix, target selection and environmental clearance.

## 2026-12-25 | Four new recipes on tunnel walls
- Plugins/OculusInteractionSamples/Source/OculusInteractionSamples/Public/AlchemyRecipe.h Resolve allows both ground and wall reach. Private/StoneTechnique.h/.cpp CastAt projects the target chest back to the touched wall, validates the panel, and keeps the lane clear of the player. Tick carries a seal from hand to exit. Spear strikes across the corridor, guillotine closes across the wall normal, Grand Prison binds up to five grounded targets. Golem grows a forearm from the wall and Strike uses ELaunch::Punch at 2100 for physical contact, pin and release. Floor uppercut unchanged. Requires an eligible level wall and actual opposite static collision for a pin.
- Private/RingTest.cpp covers retained wall gestures for all four and existing ground casts. Private/WallPunchTest.cpp Alchemy.Combat.WallGolem simulates collision with SM_FT_Wall, dent, hold and ragdoll release. Win64 Development module built. 14/14 Alchemy passed (-nosound). Pending headset checks on both sides and recessed sections.

## 2026-12-25 | Stone Golem wall snap finisher
- Plugins/OculusInteractionSamples/Source/OculusInteractionSamples/Private/StoneTechnique.cpp and FireSentry.h/.cpp. ELaunch::Golem uses punch physics but opens a torso query capsule for 1.8 s only on a real wall pin. GetPinnedSnapPoint and ReservePinnedSnap consume one hit without re-counting a defeat. Unused pins drop normally.
- Private/IsdkSamplePawnClass.cpp, Public/IsdkSamplePawnClass.h, Private/SnapFireball.h/.cpp. TrySnap assists a visible pinned torso near gaze with clear hand path, extends only assisted shot range. BeginFinish at torso and eject along wall normal after windup.
- Private/WallPunchTest.cpp. Alchemy.Combat.WallGolem.Drop, Snap and LongSnap verify actual panel, unassisted release, one blast at torso, ragdoll and >10 m shot. Win64 Development module built, 16/16 Alchemy passed (-nosound). Pending headset timing check.

## 2026-12-25 | Snap fire line blinks and breaks | Claude Code
- User: in D:/Anohi/SnapShot.mp4 the fire line of a snap blinks and is broken up; ours was one unbroken wave that only dimmed.
- New Private/SnapBolt.h/.cpp (ASnapBolt: Strike, Reach, Land, Warm) with M_SnapBolt (hand to target) and M_SnapSpark (star, then forks around the fingers), made by Tools/FireFX/import_snap_bolt.py. Three lights at 0-.07, .115-.185 and .23-.31 s, fully dark in between, a new and more broken drawing each time. Never more than three per snap (photosensitivity). The shape is laid out in view angle, so it does not stretch with distance.
- Private/SnapFireball.h/.cpp: ribbons and the 13 cm hand sprite of a snap replaced by ASnapBolt, which outlives the shot. A joined second hand gets its own bolt; one carries on from the junction. M_FlashFilament is unchanged and still used by GestureCasting and WallSpike.
- Private/IsdkSamplePawnClass.cpp BeginPlay: ASnapBolt::Warm, otherwise the first snap of a session missed its first light while shaders loaded.
- Private/SnapWallTest.cpp checks the bolt. Win64 Development module built, 16/16 Alchemy passed (-nosound). Headset look not checked.

## 2026-12-25 | Snap spark back to the old one | Claude Code
- User: no star at the fingers, use the earlier spark. The blinking line to the target stays.
- M_SnapSpark and its sheet in Private/SnapBolt.h/.cpp and Tools/FireFX/import_snap_bolt.py are removed. Private/SnapFireball.cpp again puts the 13 cm M_SnapFire sprite on the snapping hand (.24 s) and on a joined second hand (.18 s). Supersedes those parts of the entry above.
- Private/SnapWallTest.cpp checks that the bolt is one line. Win64 Development module built, 16/16 Alchemy passed (-nosound). Headset look not checked.

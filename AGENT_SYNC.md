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

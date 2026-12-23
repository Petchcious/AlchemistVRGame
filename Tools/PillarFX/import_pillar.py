from pathlib import Path
import unreal as u

task = u.AssetImportTask()
task.filename = str(Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir())) / "SourceAudio/Pillar/S_PillarBurst.wav")
task.destination_path = "/Game/Gloves"
task.automated = task.replace_existing = task.save = True
u.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
sound = u.EditorAssetLibrary.load_asset("/Game/Gloves/S_PillarBurst")
assert sound and sound.get_editor_property("duration") > .3
u.log("PILLAR_BURST_READY")

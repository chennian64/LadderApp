using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.OnlineHelp;

namespace _3S.CoDeSys.AlarmConfigurationEditors.DatabaseFileAlarmStorage;

[TypeGuid("{ACF0DE2E-D817-4307-BE4F-80C0CEC02099}")]
[AssociatedOnlineHelpTopic("CODESYS.chm::/_cds_obj_alarm_storage.htm")]
internal sealed class DatabaseFileAlarmStorageObjectEditorView : AbstractAlarmStorageObjectEditorView
{
	protected override string SmallIconName => "_3S.CoDeSys.AlarmConfigurationEditors.Resources.AlarmStorageFilesystemSmall.ico";
}

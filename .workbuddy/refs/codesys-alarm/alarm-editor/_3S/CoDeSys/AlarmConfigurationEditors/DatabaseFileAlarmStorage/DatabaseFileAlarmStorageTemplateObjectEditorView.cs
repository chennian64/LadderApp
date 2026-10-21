using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.OnlineHelp;

namespace _3S.CoDeSys.AlarmConfigurationEditors.DatabaseFileAlarmStorage;

[TypeGuid("{9E667F22-F22E-43C6-8E1D-EC709332D1DC}")]
[AssociatedOnlineHelpTopic("CODESYS.chm::/_cds_obj_alarm_storage.htm")]
internal sealed class DatabaseFileAlarmStorageTemplateObjectEditorView : AbstractAlarmStorageObjectEditorView
{
	protected override string SmallIconName => "_3S.CoDeSys.AlarmConfigurationEditors.Resources.AlarmStorageTemplateSmall.ico";
}

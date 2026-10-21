using System.Drawing;
using _3S.CoDeSys.AlarmConfigurationEditors.Common;
using _3S.CoDeSys.AlarmConfigurationEditors.Common.Commands;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.OnlineHelp;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.Commands;

[TypeGuid("{D883C5F7-2E05-4B16-B0C9-CA36F1DA2B80}")]
[AssociatedOnlineHelpTopic("CODESYS.chm::/_cds_obj_alarm_group.htm")]
internal sealed class AddLatchVarColumnCommand : AbstractContextMenuCommand
{
	private static readonly string[] BATCH_COMMAND = new string[2] { "AlarmConfig", "AddLatchVarColumn" };

	public override string[] BatchCommand => BATCH_COMMAND;

	public override string Description => Strings.AddLatchVarColumnCommandDescription;

	public override string Name => Strings.AddLatchVarColumnCommandName;

	public override Icon SmallIcon => Utils.GetIcon("AddLatchVarColumnSmall");

	public override bool IsVisible(bool bContextMenu)
	{
		bool result = false;
		if (bContextMenu && APEnvironment.Engine.Frame != null && APEnvironment.Engine.Frame.EditorViewInFront != null && APEnvironment.Engine.Frame.EditorViewInFront == APEnvironment.Engine.Frame.ActiveView)
		{
			result = APEnvironment.Engine.Frame.EditorViewInFront is AlarmGroupObjectEditorView;
		}
		return result;
	}

	public override void ExecuteBatch(string[] arguments)
	{
		Utils.GetAlarmGroupObjectEditorController()?.AddLatchVariable();
	}

	private AlarmGroupObjectEditorController GetController()
	{
		AlarmGroupObjectEditorController result = null;
		if (APEnvironment.Engine.Frame != null && APEnvironment.Engine.Frame.EditorViewInFront != null && APEnvironment.Engine.Frame.EditorViewInFront is AlarmGroupObjectEditorView)
		{
			result = ((AlarmGroupObjectEditorView)(object)APEnvironment.Engine.Frame.EditorViewInFront).GetController();
		}
		return result;
	}
}

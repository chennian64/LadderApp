using System.Drawing;
using _3S.CoDeSys.AlarmConfigurationEditors.Common;
using _3S.CoDeSys.AlarmConfigurationEditors.Common.Commands;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.OnlineHelp;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.Commands;

[TypeGuid("{B418F669-2194-4F06-A388-A4B262893CD0}")]
[AssociatedOnlineHelpTopic("CODESYS.chm::/_cds_obj_alarm_group.htm")]
internal sealed class RemoveLatchVarColumnCommand : AbstractContextMenuCommand
{
	private static readonly string[] BATCH_COMMAND = new string[2] { "AlarmConfig", "RemoveLatchVarColumn" };

	public override string[] BatchCommand => BATCH_COMMAND;

	public override string Description => Strings.RemoveLatchVarColumnCommandDescription;

	public override bool Enabled => 2 < GetSelectedLatchVarIndex();

	public override string Name => Strings.RemoveLatchVarColumnCommandName;

	public override Icon SmallIcon => Utils.GetIcon("RemoveLatchVarColumnSmall");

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
		AlarmGroupObjectEditorController alarmGroupObjectEditorController = Utils.GetAlarmGroupObjectEditorController();
		if (alarmGroupObjectEditorController != null)
		{
			int selectedLatchVarIndex = GetSelectedLatchVarIndex();
			alarmGroupObjectEditorController.RemoveLatchVariable(selectedLatchVarIndex);
		}
	}

	private int GetSelectedLatchVarIndex()
	{
		int result = -1;
		if (APEnvironment.Engine.Frame != null && APEnvironment.Engine.Frame.EditorViewInFront != null && APEnvironment.Engine.Frame.EditorViewInFront == APEnvironment.Engine.Frame.ActiveView && APEnvironment.Engine.Frame.EditorViewInFront is AlarmGroupObjectEditorView { FocussedTableColumnIndex: var focussedTableColumnIndex })
		{
			Utils.AlarmColumnLookup.IsLatchVariable(focussedTableColumnIndex, ref result);
		}
		return result;
	}
}

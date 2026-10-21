using System.Drawing;
using _3S.CoDeSys.AlarmConfigurationEditors.Common;
using _3S.CoDeSys.AlarmConfigurationEditors.Common.Commands;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.OnlineHelp;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.Commands;

[TypeGuid("{55FF7EF1-F578-4A3B-AEBE-769818F63C3F}")]
[AssociatedOnlineHelpTopic("CODESYS.chm::/_cds_obj_alarm_group.htm")]
internal sealed class RemoveMessageColumnCommand : AbstractContextMenuCommand
{
	private static readonly string[] BATCH_COMMAND = new string[2] { "AlarmConfig", "RemoveMessageColumn" };

	public override string[] BatchCommand => BATCH_COMMAND;

	public override string Description => Strings.RemoveMessageColumnCommandDescription;

	public override bool Enabled => 2 <= GetSelectedMessageColumnIndex();

	public override string Name => Strings.RemoveMessageColumnCommandName;

	public override Icon SmallIcon => Utils.GetIcon("RemoveMessageColumnSmall");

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
			int selectedMessageColumnIndex = GetSelectedMessageColumnIndex();
			alarmGroupObjectEditorController.RemoveMessage(selectedMessageColumnIndex);
		}
	}

	private int GetSelectedMessageColumnIndex()
	{
		int result = -1;
		if (APEnvironment.Engine.Frame != null && APEnvironment.Engine.Frame.EditorViewInFront != null && APEnvironment.Engine.Frame.EditorViewInFront == APEnvironment.Engine.Frame.ActiveView && APEnvironment.Engine.Frame.EditorViewInFront is AlarmGroupObjectEditorView { FocussedTableColumnIndex: var focussedTableColumnIndex })
		{
			Utils.AlarmColumnLookup.IsMessageColumn(focussedTableColumnIndex, ref result);
		}
		return result;
	}
}

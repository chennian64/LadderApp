using System.Drawing;
using _3S.CoDeSys.AlarmConfigurationEditors.Common;
using _3S.CoDeSys.AlarmConfigurationEditors.Common.Commands;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.OnlineHelp;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.Commands;

[TypeGuid("{6676BF55-D697-4F23-98F6-9458CA36E91E}")]
[AssociatedOnlineHelpTopic("CODESYS.chm::/_cds_obj_alarm_group.htm")]
internal sealed class AddMessageColumnCommand : AbstractContextMenuCommand
{
	private static readonly string[] BATCH_COMMAND = new string[2] { "AlarmConfig", "AddMessageColumn" };

	public override string[] BatchCommand => BATCH_COMMAND;

	public override string Description => Strings.AddMessageColumnCommandDescription;

	public override string Name => Strings.AddMessageColumnCommandName;

	public override Icon SmallIcon => Utils.GetIcon("AddMessageColumnSmall");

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
		Utils.GetAlarmGroupObjectEditorController()?.AddMessage();
	}
}

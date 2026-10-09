using System.Drawing;
using _3S.CoDeSys.Core.Commands;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.OnlineHelp;

namespace _3S.CoDeSys.NWLEditor;

[TypeGuid("{ED36BE20-2E35-46de-A1E9-939C104BE5B5}")]
[AssociatedOnlineHelpTopic("codesys.chm::/_cds_cmd_il_delete_il_line.htm")]
[AssociatedOnlineHelpTopic("core.NWLEditor.FBDLD.chm::/Delete_IL_line.htm")]
public class DeleteILLine : BaseNetworkCommand, IStandardCommand, ICommand
{
	private static readonly string[] BATCH_COMMAND = new string[2] { "network", "deleteilline" };

	public string Description => Strings.DeleteILLineCommand_Description;

	public override string Name => Strings.DeleteILLineCommand_Name;

	public override Icon SmallIcon => Icons.NWLDeleteILLineSmall;

	public string[] BatchCommand => BATCH_COMMAND;

	public override bool IsVisible(bool bContextMenu)
	{
		//IL_0010: Unknown result type (might be due to invalid IL or missing references)
		//IL_0016: Invalid comparison between Unknown and I4
		if (Common.NWLEditorInFront == null)
		{
			return base.IsVisible(bContextMenu);
		}
		if ((int)base.Mode == 2)
		{
			if (bContextMenu)
			{
				return Common.FocusedNWLEditor != null;
			}
			return true;
		}
		return false;
	}

	public override void ExecuteBatchSpecific(NWLEditor editor, string[] arguments)
	{
		editor.DeleteILLine(arguments);
	}
}

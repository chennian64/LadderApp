using System.Drawing;
using _3S.CoDeSys.Core.Commands;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.OnlineHelp;

namespace _3S.CoDeSys.NWLEditor;

[TypeGuid("{E0A53B0F-161C-4119-93D8-FFBEEC57EE63}")]
[AssociatedOnlineHelpTopic("codesys.chm::/_cds_cmd_il_insert_il_line_below.htm")]
[AssociatedOnlineHelpTopic("core.NWLEditor.FBDLD.chm::/Insert_IL_line_below.htm")]
public class InsertILLine : BaseNetworkCommand, IStandardCommand, ICommand
{
	private static readonly string[] BATCH_COMMAND = new string[2] { "network", "insertilline" };

	public string Description => Strings.InsertILLineCommand_Description;

	public override string Name => Strings.InsertILLineCommand_Name;

	public override Pos OptionalPositionArgument => Pos.Down;

	public override Icon SmallIcon => Icons.NWLInsertILLineSmall;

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
		editor.InsertILLine(arguments);
	}
}

using System.Drawing;
using _3S.CoDeSys.Core.Commands;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.OnlineHelp;

namespace _3S.CoDeSys.NWLEditor;

[TypeGuid("{855887F9-51C7-4517-A9E1-C844E9DC040F}")]
[AssociatedOnlineHelpTopic("codesys.chm::/_cds_cmd_fbd_ld_il_insert_return.htm")]
[AssociatedOnlineHelpTopic("core.NWLEditor.FBDLD.chm::/Insert_Return.htm")]
public class InsertReturn : BaseNetworkCommand, IStandardCommand, ICommand
{
	private static readonly string[] BATCH_COMMAND = new string[2] { "network", "insertreturn" };

	public string Description => Strings.InsertReturnCommand_Description;

	public override string Name => Strings.InsertReturnCommand_Name;

	public override string OptionalModifierArgument => "return";

	public override string OptionalNameArgument => string.Empty;

	public override Pos OptionalPositionArgument => Pos.End;

	public override Icon SmallIcon => Icons.NWLReturnSmall;

	public override bool Enabled
	{
		get
		{
			//IL_005b: Unknown result type (might be due to invalid IL or missing references)
			//IL_0061: Invalid comparison between Unknown and I4
			if (base.Enabled)
			{
				if (base.Editor.Adapter.IsSafetyBasicPOUObject)
				{
					return false;
				}
				if (_cell is AbstractNWLConnectorCell abstractNWLConnectorCell)
				{
					return abstractNWLConnectorCell.AcceptsReturn;
				}
				if (_cell is NWLContactCell { Coil: not false })
				{
					return true;
				}
				NWLTextCell nWLTextCell = _cell as NWLTextCell;
				if ((int)base.Mode == 2 && nWLTextCell != null && nWLTextCell.IsILLine)
				{
					return true;
				}
				if (_cell is NWLNetworkCell && (((NWLNetworkCell)_cell).HiddenInsertion & Pos.End) == 0)
				{
					return true;
				}
				if (_cell is NWLExecutionControlCell)
				{
					return true;
				}
			}
			return false;
		}
	}

	public string[] BatchCommand => BATCH_COMMAND;

	public override void ExecuteBatchSpecific(NWLEditor editor, string[] arguments)
	{
		editor.InsertAssign(arguments);
	}
}

using System.Drawing;
using _3S.CoDeSys.Core.Commands;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.OnlineHelp;

namespace _3S.CoDeSys.NWLEditor;

[TypeGuid("{7906B723-7CA2-4353-85CA-ECD91011B1DB}")]
[AssociatedOnlineHelpTopic("codesys.chm::/_cds_cmd_fbd_ld_il_insert_branch_above.htm")]
[AssociatedOnlineHelpTopic("core.NWLEditor.FBDLD.chm::/Insert_Branch_Above.htm")]
public class InsertBranchAbove : BaseNetworkCommand, IStandardCommand, ICommand
{
	private static readonly string[] BATCH_COMMAND = new string[2] { "network", "insertbranchabove" };

	public string Description => Strings.InsertBranchCommandAbove_Description;

	public override string Name => Strings.InsertBranchCommandAbove_Name;

	public override Icon SmallIcon => Icons.NWLBranchAboveSmall;

	public override Pos OptionalPositionArgument => Pos.Up;

	public override bool Enabled
	{
		get
		{
			if (base.Enabled)
			{
				if (_cell != null && _cell.TopLevelParent is NWLNetworkCell && (_cell.TopLevelParent as NWLNetworkCell).ReadOnly)
				{
					return false;
				}
				if (_cell is AbstractNWLConnectorCell abstractNWLConnectorCell)
				{
					if (abstractNWLConnectorCell is NWLBranchConnectorCell)
					{
						return !abstractNWLConnectorCell.Input;
					}
					return false;
				}
			}
			return false;
		}
	}

	public string[] BatchCommand => BATCH_COMMAND;

	public override void ExecuteBatchSpecific(NWLEditor editor, string[] arguments)
	{
		editor.InsertDemux(arguments);
	}
}

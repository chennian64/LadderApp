using System.Drawing;
using _3S.CoDeSys.Core.Commands;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.OnlineHelp;

namespace _3S.CoDeSys.NWLEditor;

[TypeGuid("{D9F255D2-CD6F-4fc5-B720-D780965F1A91}")]
[AssociatedOnlineHelpTopic("codesys.chm::/_cds_cmd_fbd_ld_il_insert_branch_below.htm")]
[AssociatedOnlineHelpTopic("core.NWLEditor.FBDLD.chm::/Insert_Branch_Below.htm")]
public class InsertBranchBelow : BaseNetworkCommand, IStandardCommand, ICommand
{
	private static readonly string[] BATCH_COMMAND = new string[2] { "network", "insertbranchbelow" };

	public string Description => Strings.InsertBranchCommandBelow_Description;

	public override string Name => Strings.InsertBranchCommandBelow_Name;

	public override Icon SmallIcon => Icons.NWLBranchBelowSmall;

	public override Pos OptionalPositionArgument => Pos.Down;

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

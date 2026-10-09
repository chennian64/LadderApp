using System.Drawing;
using _3S.CoDeSys.Core.Commands;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.OnlineHelp;

namespace _3S.CoDeSys.NWLEditor;

[TypeGuid("{31D4A564-01C1-4c05-B3C5-1855409261A0}")]
[AssociatedOnlineHelpTopic("core.NWLEditor.FBDLD.chm::/Insert_Network_below.htm")]
[AssociatedOnlineHelpTopic("codesys.chm::/_cds_cmd_fbd_ld_il_insert_network_below.htm")]
public class InsertNetworkBelowCommand : BaseNetworkCommand, IStandardCommand, ICommand
{
	private static readonly string[] BATCH_COMMAND = new string[2] { "network", "insertnetworkbelow" };

	public string Description => Strings.InsertNetworkAfterCommand_Description;

	public override string Name => Strings.InsertNetworkAfterCommand_Name;

	public override Pos OptionalPositionArgument => Pos.Down;

	public override Icon SmallIcon => Icons.NWLInsertNetworkAfterSmall;

	public override bool Enabled
	{
		get
		{
			//IL_0016: Unknown result type (might be due to invalid IL or missing references)
			//IL_001c: Invalid comparison between Unknown and I4
			if (base.Enabled)
			{
				if (!(_cell is NWLNetworkCell))
				{
					return (int)base.Mode == 2;
				}
				return true;
			}
			return false;
		}
	}

	public string[] BatchCommand => BATCH_COMMAND;

	public override void ExecuteBatchSpecific(NWLEditor editor, string[] arguments)
	{
		editor.InsertNetwork(arguments);
	}
}

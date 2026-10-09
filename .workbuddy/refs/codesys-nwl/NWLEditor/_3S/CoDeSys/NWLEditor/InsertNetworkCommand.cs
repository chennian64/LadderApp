using System.Drawing;
using _3S.CoDeSys.Core.Commands;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.OnlineHelp;

namespace _3S.CoDeSys.NWLEditor;

[TypeGuid("{30E83EE9-FC64-4a97-894A-C861B60334D1}")]
[AssociatedOnlineHelpTopic("codesys.chm::/_cds_cmd_fbd_ld_il_insert_network.htm")]
[AssociatedOnlineHelpTopic("core.NWLEditor.FBDLD.chm::/Insert_Network.htm")]
public class InsertNetworkCommand : BaseNetworkCommand, IStandardCommand, ICommand
{
	private static readonly string[] BATCH_COMMAND = new string[2] { "network", "insertnetwork" };

	public string Description => Strings.InsertNetworkCommand_Description;

	public override string Name => Strings.InsertNetworkCommand_Name;

	public override Pos OptionalPositionArgument => Pos.Up;

	public override Icon SmallIcon => Icons.NWLInsertNetworkSmall;

	public override bool Enabled
	{
		get
		{
			//IL_001e: Unknown result type (might be due to invalid IL or missing references)
			//IL_0024: Invalid comparison between Unknown and I4
			if (base.Enabled)
			{
				if (!(_cell is NWLNetworkCell) && _cell != null)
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

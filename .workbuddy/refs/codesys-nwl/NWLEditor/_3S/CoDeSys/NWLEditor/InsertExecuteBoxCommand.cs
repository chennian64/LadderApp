using System.Drawing;
using _3S.CoDeSys.Core.Commands;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.OnlineHelp;
using _3S.CoDeSys.NWLObject;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.NWLEditor;

[TypeGuid("{133C60C9-905C-48D2-A19F-E99A38954BA9}")]
[AssociatedOnlineHelpTopic("codesys.chm::/_cds_fbd_il_ld_element_execute.htm")]
[AssociatedOnlineHelpTopic("codesys.chm::/cds_cmd_fbd_ld_il_execute.htm")]
public class InsertExecuteBoxCommand : BaseNetworkCommand, IStandardCommand, ICommand
{
	private static readonly string[] BATCH_COMMAND = new string[2] { "network", "insertexecutebox" };

	public string Description => Strings.InsertExecuteBoxCommandDescription;

	public override string Name => Strings.InsertExecuteBoxCommandName;

	public override Icon SmallIcon => Icons.NWLBoxExecute;

	public override bool Enabled
	{
		get
		{
			//IL_0009: Unknown result type (might be due to invalid IL or missing references)
			//IL_000e: Unknown result type (might be due to invalid IL or missing references)
			//IL_000f: Unknown result type (might be due to invalid IL or missing references)
			//IL_0012: Unknown result type (might be due to invalid IL or missing references)
			//IL_0014: Invalid comparison between Unknown and I4
			if (base.Enabled)
			{
				NWLDisplayMode mode = base.Mode;
				if (((int)mode == 0 || (int)mode == 1) && ((_cell is NWLNetworkCell && (((NWLNetworkCell)_cell).HiddenInsertion & Pos.End) == 0) || (_cell is NWLContactCell && !((NWLContactCell)_cell).NoDropBoxes) || (_cell is AbstractNWLConnectorCell && ((AbstractNWLConnectorCell)_cell).AcceptsBox)))
				{
					return true;
				}
			}
			return false;
		}
	}

	public string[] BatchCommand => BATCH_COMMAND;

	public override string[] CreateBatchArguments()
	{
		NWLEditor focusedNWLEditor = Common.FocusedNWLEditor;
		if (focusedNWLEditor != null)
		{
			LList<string> lList = new LList<string>();
			lList.Add(Common.EXECUTEBOX_TYPE);
			lList.Add("???");
			lList.Add("0");
			lList.Add("eneno");
			lList.Add("");
			lList.Add(string.Empty);
			return focusedNWLEditor.GetSelectionAsArgument(lList);
		}
		return null;
	}

	public override void ExecuteBatchSpecific(NWLEditor editor, string[] arguments)
	{
		editor.InsertSTBox(arguments);
	}
}

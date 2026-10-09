using _3S.CoDeSys.Core.Commands;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.NWLEditor;

[TypeGuid("{305EFBBE-D6BB-4E36-A849-AA2BAD95D840}")]
public class ToggleParallelModeCommand : BaseNetworkCommand, IStandardCommand, ICommand
{
	private static readonly string[] BATCH_COMMAND = new string[2] { "parallel", "togglemode" };

	public string[] BatchCommand => BATCH_COMMAND;

	public string Description => Strings.ToggleParallelModeCommand_Description;

	public override string Name => Strings.ToggleParallelModeCommand_Name;

	public override bool Enabled
	{
		get
		{
			_cell = base.Editor?.FocusedCell;
			if (_cell is NWLBraceConnectorCell && ((NWLBraceConnectorCell)_cell).AllowParallelConversion)
			{
				return true;
			}
			return false;
		}
	}

	public override string[] CreateBatchArguments()
	{
		NWLEditor focusedNWLEditor = Common.FocusedNWLEditor;
		if (focusedNWLEditor != null)
		{
			LList<string> lList = new LList<string>();
			focusedNWLEditor.GetSelectionAsArgument(lList);
			return lList.ToArray();
		}
		return null;
	}

	public override void ExecuteBatchSpecific(NWLEditor editor, string[] arguments)
	{
		editor.ToggleParallelMode(arguments);
	}
}

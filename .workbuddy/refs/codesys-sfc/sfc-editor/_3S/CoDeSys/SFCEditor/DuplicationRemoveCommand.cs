using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Commands;
using _3S.CoDeSys.Core.Components;

namespace _3S.CoDeSys.SFCEditor;

[TypeGuid("{2A53EE11-E83B-4E1F-A402-A87F5AE7ACAB}")]
public class DuplicationRemoveCommand : BaseSFCCommand, IStandardCommand, ICommand
{
	private static readonly string[] BATCH_COMMAND = new string[2] { "sfc", "duplicationremove" };

	public string[] BatchCommand => BATCH_COMMAND;

	public override string Name => Strings.GetString("Command.DuplicationRemove.Name");

	public string Description => Strings.GetString("Command.DuplicationRemove.Description");

	public override bool Enabled
	{
		get
		{
			//IL_000a: Unknown result type (might be due to invalid IL or missing references)
			SFCEditor focusedSFCEditor = Common.FocusedSFCEditor;
			if (focusedSFCEditor != null && focusedSFCEditor.OnlineState.InstancePath == null)
			{
				return true;
			}
			return false;
		}
	}

	public void ExecuteBatch(string[] arguments)
	{
		//IL_000a: Unknown result type (might be due to invalid IL or missing references)
		//IL_0032: Unknown result type (might be due to invalid IL or missing references)
		//IL_0038: Invalid comparison between Unknown and I4
		SFCEditor focusedSFCEditor = Common.FocusedSFCEditor;
		if (focusedSFCEditor != null && focusedSFCEditor.OnlineState.InstancePath == null && (int)((IMessageServiceWithKeys)APEnvironment.MessageService).Prompt(Strings.GetString("Message.AskRemoveDuplication"), (PromptChoice)2, (PromptResult)3, "RemoveDuplication", new object[0]) == 2)
		{
			focusedSFCEditor.ChangeObjectDuplicationMode(bSet: false);
		}
	}

	public override bool IsVisible(bool bContextMenu)
	{
		if (Enabled)
		{
			return !bContextMenu;
		}
		return false;
	}
}

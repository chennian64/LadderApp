using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Commands;
using _3S.CoDeSys.Core.Components;

namespace _3S.CoDeSys.SFCEditor;

[TypeGuid("{1E3E7143-9A10-4082-88FC-3BFD4FF4491A}")]
public class DuplicationSetCommand : BaseSFCCommand, IStandardCommand, ICommand
{
	private static readonly string[] BATCH_COMMAND = new string[2] { "sfc", "setduplicate" };

	public string[] BatchCommand => BATCH_COMMAND;

	public override string Name => Strings.GetString("Command.DuplicationSet.Name");

	public string Description => Strings.GetString("Command.DuplicationSet.Description");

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
		if (focusedSFCEditor != null && focusedSFCEditor.OnlineState.InstancePath == null && (int)((IMessageServiceWithKeys)APEnvironment.MessageService).Prompt(Strings.GetString("Message.AskSetDuplication"), (PromptChoice)2, (PromptResult)3, "SetDuplication", new object[0]) == 2)
		{
			focusedSFCEditor.ChangeObjectDuplicationMode(bSet: true);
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

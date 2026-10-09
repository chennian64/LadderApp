using System;
using System.Diagnostics.CodeAnalysis;
using System.Drawing;
using _3S.CoDeSys.Core.Commands;
using _3S.CoDeSys.Core.Components;

namespace _3S.CoDeSys.SFCEditor;

[TypeGuid("{376046E4-F3B0-4824-AA09-0359E558C665}")]
[SuppressMessage("AP.Patterns", "Pat002", Justification = "No F1 help available")]
public class AddEntryActionCommand : BaseSFCCommand, IStandardCommand, ICommand
{
	private static readonly string[] BATCH_COMMAND = new string[2] { "sfc", "addentryaction" };

	public string Description => Strings.GetString("Command.AddEntryAction.Description");

	public override string Name => Strings.GetString("Command.AddEntryAction.Name");

	public override bool Enabled
	{
		get
		{
			if (base.Enabled)
			{
				SFCEditor focusedSFCEditor = Common.FocusedSFCEditor;
				if (focusedSFCEditor != null)
				{
					return focusedSFCEditor.AddEntryExitActionEnabled(bExit: false);
				}
			}
			return false;
		}
	}

	public override Icon SmallIcon => Strings.GetIcon("AddEntryAction.ico");

	public string[] BatchCommand => BATCH_COMMAND;

	public void ExecuteBatch(string[] arguments)
	{
		//IL_0012: Unknown result type (might be due to invalid IL or missing references)
		//IL_0034: Unknown result type (might be due to invalid IL or missing references)
		if (APEnvironment.Engine.Frame == null)
		{
			throw new BatchInteractiveException(BatchCommand);
		}
		if (arguments == null)
		{
			throw new ArgumentNullException("arguments");
		}
		if (arguments.Length != 0)
		{
			throw new BatchTooManyArgumentsException(BatchCommand, arguments.Length, 0);
		}
		Common.FocusedSFCEditor?.AddEntryExitAction(bExit: false);
	}
}

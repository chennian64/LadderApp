using System;
using System.Diagnostics.CodeAnalysis;
using System.Drawing;
using _3S.CoDeSys.Core.Commands;
using _3S.CoDeSys.Core.Components;

namespace _3S.CoDeSys.SFCEditor;

[TypeGuid("{F8889734-074A-4c26-B8DD-7E32F6578C1B}")]
[SuppressMessage("AP.Patterns", "Pat002", Justification = "No F1 help available")]
public class AddExitActionCommand : BaseSFCCommand, IStandardCommand, ICommand
{
	private static readonly string[] BATCH_COMMAND = new string[2] { "sfc", "addexitaction" };

	public string Description => Strings.GetString("Command.AddExitAction.Description");

	public override string Name => Strings.GetString("Command.AddExitAction.Name");

	public override bool Enabled
	{
		get
		{
			if (base.Enabled)
			{
				SFCEditor focusedSFCEditor = Common.FocusedSFCEditor;
				if (focusedSFCEditor != null)
				{
					return focusedSFCEditor.AddEntryExitActionEnabled(bExit: true);
				}
			}
			return false;
		}
	}

	public override Icon SmallIcon => Strings.GetIcon("AddExitAction.ico");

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
		Common.FocusedSFCEditor?.AddEntryExitAction(bExit: true);
	}
}

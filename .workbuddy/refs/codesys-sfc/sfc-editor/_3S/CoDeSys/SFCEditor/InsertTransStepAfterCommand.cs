using System;
using System.Drawing;
using _3S.CoDeSys.Core.Commands;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.OnlineHelp;

namespace _3S.CoDeSys.SFCEditor;

[TypeGuid("{351754C0-5B83-4218-80E1-F0E80E657F72}")]
[AssociatedOnlineHelpTopic("codesys.chm::/_cds_cmd_sfc_insert_step_transition_after.htm")]
[AssociatedOnlineHelpTopic("core.SFCEditor.SFC.chm::/Insert_step-transition_after.htm")]
public class InsertTransStepAfterCommand : BaseSFCCommand, IStandardCommand, ICommand
{
	private static readonly string[] BATCH_COMMAND = new string[2] { "sfc", "inserttransstepafter" };

	public string Description => Strings.GetString("Command.InsertTransStepAfter.Description");

	public override string Name => Strings.GetString("Command.InsertTransStepAfter.Name");

	public override bool Enabled
	{
		get
		{
			if (base.Enabled)
			{
				SFCEditor focusedSFCEditor = Common.FocusedSFCEditor;
				if (focusedSFCEditor != null)
				{
					return focusedSFCEditor.InsertTransStepEnabled(bAfter: true);
				}
			}
			return false;
		}
	}

	public override Icon SmallIcon => Strings.GetIcon("InsertTransStepAfter.ico");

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
		Common.FocusedSFCEditor?.InsertTransStep(bAfter: true);
	}
}

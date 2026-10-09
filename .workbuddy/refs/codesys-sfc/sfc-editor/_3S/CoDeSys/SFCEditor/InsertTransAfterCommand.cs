using System;
using System.Drawing;
using _3S.CoDeSys.Core.Commands;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.OnlineHelp;

namespace _3S.CoDeSys.SFCEditor;

[TypeGuid("{BBC7BC6A-E9C3-4E40-B88F-BDDB6C9BEFB0}")]
[AssociatedOnlineHelpTopic("codesys.chm::/_cds_cmd_sfc_insert_step_transition_after.htm")]
[AssociatedOnlineHelpTopic("core.SFCEditor.SFC.chm::/Insert_transition_after.htm")]
public class InsertTransAfterCommand : BaseSFCCommand, IStandardCommand, ICommand
{
	private static readonly string[] BATCH_COMMAND = new string[2] { "sfc", "inserttransafter" };

	public string Description => Strings.GetString("Command.InsertTransAfter.Description");

	public override string Name => Strings.GetString("Command.InsertTransAfter.Name");

	public override bool Enabled
	{
		get
		{
			if (base.Enabled)
			{
				SFCEditor focusedSFCEditor = Common.FocusedSFCEditor;
				if (focusedSFCEditor != null)
				{
					return focusedSFCEditor.InsertTransEnabled(bAfter: true);
				}
			}
			return false;
		}
	}

	public override Icon SmallIcon => Strings.GetIcon("InsertTransAfter.ico");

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
		Common.FocusedSFCEditor?.InsertTrans(bAfter: true);
	}
}

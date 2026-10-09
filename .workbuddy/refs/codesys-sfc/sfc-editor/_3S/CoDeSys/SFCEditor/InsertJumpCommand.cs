using System;
using System.Drawing;
using _3S.CoDeSys.Core.Commands;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.OnlineHelp;

namespace _3S.CoDeSys.SFCEditor;

[TypeGuid("{05BADF67-3260-4987-B35D-7E91E65405D1}")]
[AssociatedOnlineHelpTopic("codesys.chm::/_cds_cmd_sfc_insert_jump.htm")]
[AssociatedOnlineHelpTopic("core.SFCEditor.SFC.chm::/Insert_jump.htm")]
public class InsertJumpCommand : BaseSFCCommand, IStandardCommand, ICommand
{
	private static readonly string[] BATCH_COMMAND = new string[2] { "sfc", "insertjump" };

	public string Description => Strings.GetString("Command.InsertJump.Description");

	public override string Name => Strings.GetString("Command.InsertJump.Name");

	public override bool Enabled
	{
		get
		{
			if (base.Enabled)
			{
				SFCEditor focusedSFCEditor = Common.FocusedSFCEditor;
				if (focusedSFCEditor != null)
				{
					return focusedSFCEditor.InsertJumpEnabled(bAfter: false);
				}
			}
			return false;
		}
	}

	public override Icon SmallIcon => Strings.GetIcon("InsertJump.ico");

	public string[] BatchCommand => BATCH_COMMAND;

	public override bool IsVisible(bool bContextMenu)
	{
		if (base.IsVisible(bContextMenu))
		{
			SFCEditor focusedSFCEditor = Common.FocusedSFCEditor;
			if (focusedSFCEditor != null)
			{
				return focusedSFCEditor.InsertJumpEnabled(bAfter: false, bContextMenu);
			}
		}
		return false;
	}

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
		Common.FocusedSFCEditor?.InsertJump(bAfter: false);
	}
}

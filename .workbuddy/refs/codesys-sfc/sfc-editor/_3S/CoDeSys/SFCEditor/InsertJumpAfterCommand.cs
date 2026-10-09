using System;
using System.Drawing;
using _3S.CoDeSys.Core.Commands;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.OnlineHelp;

namespace _3S.CoDeSys.SFCEditor;

[TypeGuid("{BB80384B-5F04-4f43-A475-AEE2D3D45B1E}")]
[AssociatedOnlineHelpTopic("codesys.chm::/_cds_cmd_sfc_insert_jump_after.htm")]
[AssociatedOnlineHelpTopic("core.SFCEditor.SFC.chm::/Insert_jump_after.htm")]
public class InsertJumpAfterCommand : BaseSFCCommand, IStandardCommand, ICommand
{
	private static readonly string[] BATCH_COMMAND = new string[2] { "sfc", "insertjumpafter" };

	public string Description => Strings.GetString("Command.InsertJumpAfter.Description");

	public override string Name => Strings.GetString("Command.InsertJumpAfter.Name");

	public override bool Enabled
	{
		get
		{
			if (base.Enabled)
			{
				SFCEditor focusedSFCEditor = Common.FocusedSFCEditor;
				if (focusedSFCEditor != null)
				{
					return focusedSFCEditor.InsertJumpEnabled(bAfter: true);
				}
			}
			return false;
		}
	}

	public override Icon SmallIcon => Strings.GetIcon("InsertJumpAfter.ico");

	public string[] BatchCommand => BATCH_COMMAND;

	public override bool IsVisible(bool bContextMenu)
	{
		if (base.IsVisible(bContextMenu))
		{
			SFCEditor focusedSFCEditor = Common.FocusedSFCEditor;
			if (focusedSFCEditor != null)
			{
				return focusedSFCEditor.InsertJumpEnabled(bAfter: true, bContextMenu);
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
		Common.FocusedSFCEditor?.InsertJump(bAfter: true);
	}
}

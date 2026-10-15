using System;
using System.Drawing;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Commands;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.OnlineHelp;

namespace _3S.CoDeSys.CFCEditor;

[TypeGuid("{9CEABF91-60BE-4711-A0BE-CE7E75A0FD4B}")]
[AssociatedOnlineHelpTopic("codesys.chm::/_cds_cmd_cfc_move_down.htm")]
[AssociatedOnlineHelpTopic("core.CFCEditor.CFC.chm::/Move_Down.htm")]
public class MoveDownCommand : IStandardCommand, ICommand
{
	private static readonly string[] BATCH_COMMAND = new string[2] { "cfc", "movedown" };

	public string ToolTipText => Name;

	public Icon LargeIcon => SmallIcon;

	public string Description => Strings.MoveDownCommand_Description;

	public string Name => Strings.MoveDownCommand_Name;

	public bool Enabled => Common.FocusedCFCEditor?.CanMoveDown ?? false;

	public Icon SmallIcon => ((IEngine)APEnvironment.Engine).ResourceManager.GetIcon(GetType(), "_3S.CoDeSys.CFCEditor.Resources.MoveDownSmall.ico");

	public Guid Category => CFCCommandCategory.TypeGuid;

	public string[] BatchCommand => BATCH_COMMAND;

	public string[] CreateBatchArguments()
	{
		return new string[0];
	}

	public bool IsVisible(bool bContextMenu)
	{
		if (bContextMenu)
		{
			return Common.FocusedCFCEditor != null;
		}
		return Common.IsEditingCFCObject;
	}

	public void ExecuteBatch(string[] arguments)
	{
		//IL_001c: Unknown result type (might be due to invalid IL or missing references)
		if (arguments == null)
		{
			throw new ArgumentNullException("arguments");
		}
		if (arguments.Length != 0)
		{
			throw new BatchTooManyArgumentsException(BatchCommand, arguments.Length, 0);
		}
		Common.FocusedCFCEditor?.MoveDown();
	}

	public void AddedToUI()
	{
	}

	public void RemovedFromUI()
	{
	}
}

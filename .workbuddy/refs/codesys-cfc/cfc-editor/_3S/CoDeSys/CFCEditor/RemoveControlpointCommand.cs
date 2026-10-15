using System;
using System.Drawing;
using _3S.CoDeSys.Core.Commands;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.OnlineHelp;

namespace _3S.CoDeSys.CFCEditor;

[TypeGuid("{28E7CAC5-BABE-4996-AF04-EA8159A8C4C3}")]
[AssociatedOnlineHelpTopic("codesys.chm::/_cds_cmd_cfc_remove_control_point.htm")]
public class RemoveControlpointCommand : IStandardCommand, ICommand
{
	private static readonly string[] BATCH_COMMAND = new string[2] { "cfc", "removecheckpoint" };

	public Guid Category => CFCCommandCategory.TypeGuid;

	public string Name => Strings.RemoveControlpointCommand_Name;

	public string Description => Strings.RemoveControlpointCommand_Description;

	public string ToolTipText => Name;

	public Icon SmallIcon => null;

	public Icon LargeIcon => null;

	public bool Enabled => Common.FocusedCFCEditor?.CanRemoveControlpoint ?? false;

	public string[] BatchCommand => BATCH_COMMAND;

	public string[] CreateBatchArguments()
	{
		return new string[0];
	}

	public void AddedToUI()
	{
	}

	public void RemovedFromUI()
	{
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
		Common.FocusedCFCEditor?.RemoveControlpoint();
	}
}

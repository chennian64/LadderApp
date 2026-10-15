using System;
using System.Drawing;
using _3S.CoDeSys.Core.Commands;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.OnlineHelp;

namespace _3S.CoDeSys.CFCEditor;

[TypeGuid("{5EA86F85-21AB-427F-B927-654B649463AD}")]
[AssociatedOnlineHelpTopic("CODESYS.chm::/_cds_cmd_cfc_prepare_box_for_force.htm")]
public class PrepareBoxForForceCommand : IToggleCommand, ICommand
{
	private static readonly string[] BATCH_COMMAND = new string[2] { "cfc", "prepareforce" };

	public string[] BatchCommand => BATCH_COMMAND;

	public Guid Category => CFCCommandCategory.TypeGuid;

	public bool Checked => Common.FocusedCFCEditor?.IsPrepareBoxForForce ?? false;

	public string Description => Strings.PrepareBoxForForceCommand_Description;

	public bool Enabled => Common.FocusedCFCEditor?.CanPrepareBoxForForce ?? false;

	public Icon LargeIcon => SmallIcon;

	public string Name => Strings.PrepareBoxForForceCommand_Name;

	public bool RadioCheck => false;

	public Icon SmallIcon => null;

	public string ToolTipText => Description;

	public void AddedToUI()
	{
	}

	public string[] CreateBatchArguments()
	{
		return new string[0];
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
		try
		{
			Common.FocusedCFCEditor?.PrepareBoxForForce();
		}
		catch (OperationCanceledException)
		{
		}
	}

	public bool IsVisible(bool bContextMenu)
	{
		if (bContextMenu)
		{
			if (Enabled)
			{
				return Common.FocusedCFCEditor != null;
			}
			return false;
		}
		return Common.IsEditingCFCObject;
	}

	public void RemovedFromUI()
	{
	}
}

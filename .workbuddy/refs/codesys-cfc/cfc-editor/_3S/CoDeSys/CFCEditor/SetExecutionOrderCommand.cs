using System;
using System.Drawing;
using _3S.CoDeSys.Core.Commands;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.OnlineHelp;

namespace _3S.CoDeSys.CFCEditor;

[TypeGuid("{DCF1CB68-C372-4898-AFE5-ABEDC50BA9C8}")]
[AssociatedOnlineHelpTopic("codesys.chm::/_cds_cmd_cfc_set_execution_order.htm")]
[AssociatedOnlineHelpTopic("core.CFCEditor.CFC.chm::/Set_Execution_Order.htm")]
public class SetExecutionOrderCommand : IStandardCommand, ICommand
{
	private static readonly string[] BATCH_COMMAND = new string[2] { "cfc", "setexecutionorder" };

	public Guid Category => CFCCommandCategory.TypeGuid;

	public string Name => Strings.SetExecutionOrderCommand_Name;

	public string Description => Strings.SetExecutionOrderCommand_Description;

	public string ToolTipText => Name;

	public Icon SmallIcon => null;

	public Icon LargeIcon => SmallIcon;

	public bool Enabled => Common.FocusedCFCEditor?.CanSetExecutionOrder ?? false;

	public string[] BatchCommand => BATCH_COMMAND;

	public string[] CreateBatchArguments()
	{
		CFCEditor focusedCFCEditor = Common.FocusedCFCEditor;
		if (focusedCFCEditor != null)
		{
			int num = focusedCFCEditor.SelectExecutionOrder();
			if (num >= 0)
			{
				return new string[1] { num.ToString() };
			}
		}
		return null;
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
		//IL_001e: Unknown result type (might be due to invalid IL or missing references)
		//IL_0034: Unknown result type (might be due to invalid IL or missing references)
		//IL_0052: Unknown result type (might be due to invalid IL or missing references)
		if (arguments == null)
		{
			throw new ArgumentNullException("arguments");
		}
		if (arguments.Length < 1)
		{
			throw new BatchTooFewArgumentsException(BatchCommand, arguments.Length, 1);
		}
		if (arguments.Length > 1)
		{
			throw new BatchTooManyArgumentsException(BatchCommand, arguments.Length, 1);
		}
		if (!int.TryParse(arguments[0], out var result))
		{
			throw new BatchWrongArgumentTypeException(BatchCommand, 0, "int");
		}
		Common.FocusedCFCEditor?.SetExecutionOrder(result);
	}
}

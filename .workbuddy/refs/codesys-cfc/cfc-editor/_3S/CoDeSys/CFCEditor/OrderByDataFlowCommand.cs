using System;
using System.Drawing;
using _3S.CoDeSys.Core.Commands;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.OnlineHelp;

namespace _3S.CoDeSys.CFCEditor;

[TypeGuid("{48ECDF88-05EC-4b1f-8C25-4259CBFDCD75}")]
[AssociatedOnlineHelpTopic("codesys.chm::/_cds_cmd_cfc_order_by_dataflow.htm")]
[AssociatedOnlineHelpTopic("core.CFCEditor.CFC.chm::/Order_By_Data_Flow.htm")]
public class OrderByDataFlowCommand : IStandardCommand, ICommand
{
	private static readonly string[] BATCH_COMMAND = new string[3] { "cfc", "order", "dataflow" };

	public string ToolTipText => Name;

	public Icon LargeIcon => SmallIcon;

	public string Description => Strings.OrderByDataFlowCommand_Description;

	public string Name => Strings.OrderByDataFlowCommand_Name;

	public bool Enabled => Common.FocusedCFCEditor?.CanOrderByDataFlow ?? false;

	public Icon SmallIcon => null;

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
		Common.FocusedCFCEditor?.OrderByDataFlow();
	}

	public void AddedToUI()
	{
	}

	public void RemovedFromUI()
	{
	}
}

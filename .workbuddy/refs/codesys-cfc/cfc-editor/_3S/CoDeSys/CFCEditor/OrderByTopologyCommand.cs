using System;
using System.Drawing;
using _3S.CoDeSys.Core.Commands;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.OnlineHelp;

namespace _3S.CoDeSys.CFCEditor;

[TypeGuid("{31A3F1E1-57D8-4c4c-8777-E78117F272DF}")]
[AssociatedOnlineHelpTopic("codesys.chm::/_cds_cmd_cfc_order_by_topology.htm")]
[AssociatedOnlineHelpTopic("core.CFCEditor.CFC.chm::/Order_By_Topology.htm")]
public class OrderByTopologyCommand : IStandardCommand, ICommand
{
	private static readonly string[] BATCH_COMMAND = new string[3] { "cfc", "order", "topology" };

	public string ToolTipText => Name;

	public Icon LargeIcon => SmallIcon;

	public string Description => Strings.OrderByTopologyCommand_Description;

	public string Name => Strings.OrderByTopologyCommand_Name;

	public bool Enabled => Common.FocusedCFCEditor?.CanOrderByTopology ?? false;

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
		Common.FocusedCFCEditor?.OrderByTopology();
	}

	public void AddedToUI()
	{
	}

	public void RemovedFromUI()
	{
	}
}

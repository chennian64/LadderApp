using System;
using System.Drawing;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Commands;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.OnlineHelp;

namespace _3S.CoDeSys.CFCEditor;

[TypeGuid("{AF46EB34-B5D0-4226-A30A-CD4B08AAD3AB}")]
[AssociatedOnlineHelpTopic("codesys.chm::/_cds_cmd_cfc_create_control_point.htm")]
public class CreateControlpointCommand : IStandardCommand, ICommand
{
	private static readonly string[] BATCH_COMMAND = new string[2] { "cfc", "createcheckpoint" };

	public Guid Category => CFCCommandCategory.TypeGuid;

	public string Name => Strings.CreateControlpointCommand_Name;

	public string Description => Strings.CreateControlpointCommand_Description;

	public string ToolTipText => Name;

	public Icon SmallIcon => ((IEngine)APEnvironment.Engine).ResourceManager.GetIcon(GetType(), "_3S.CoDeSys.CFCEditor.Resources.PointerControlpoint.ico");

	public Icon LargeIcon => null;

	public bool Enabled => Common.FocusedCFCEditor?.CanCreateControlpoint ?? false;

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
		Common.FocusedCFCEditor?.CreateControlpoint();
	}
}

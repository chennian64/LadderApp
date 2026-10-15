using System;
using System.Drawing;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Commands;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.OnlineHelp;

namespace _3S.CoDeSys.CFCEditor;

[TypeGuid("{8BA75516-D455-48d6-A26B-3007A11BAF2B}")]
[AssociatedOnlineHelpTopic("codesys.chm::/_cds_cmd_cfc_connect_selected_pins.htm")]
[AssociatedOnlineHelpTopic("core.CFCEditor.CFC.chm::/Connect_Selected_Pins.htm")]
public class ConnectSelectedPinsCommand : IStandardCommand, ICommand
{
	private static readonly string[] BATCH_COMMAND = new string[2] { "cfc", "connectselectedpins" };

	public Guid Category => CFCCommandCategory.TypeGuid;

	public string Name => Strings.ConnectSelectedPinsCommand_Name;

	public string Description => Strings.ConnectSelectedPinsCommand_Description;

	public string ToolTipText => Name;

	public Icon SmallIcon => ((IEngine)APEnvironment.Engine).ResourceManager.GetIcon(GetType(), "_3S.CoDeSys.CFCEditor.Resources.ConnectSelectedPinsSmall.ico");

	public Icon LargeIcon => SmallIcon;

	public bool Enabled => Common.FocusedCFCEditor?.CanConnectSelectedPins ?? false;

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
		Common.FocusedCFCEditor?.ConnectSelectedPins();
	}
}

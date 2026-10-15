using System;
using System.Drawing;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Commands;
using _3S.CoDeSys.Core.Components;

namespace _3S.CoDeSys.CFCEditor;

[TypeGuid("{46AE2AB9-C159-427a-A903-99C241109A94}")]
public class ConnectionMarkCommand : IToggleCommand, ICommand
{
	private static readonly string[] BATCH_COMMAND = new string[2] { "cfc", "connectionmark" };

	public bool RadioCheck => false;

	public bool Checked => Common.FocusedCFCEditor?.IsConnectionMark ?? false;

	public string ToolTipText => Name;

	public Icon LargeIcon => SmallIcon;

	public string Description => Strings.ConnectionMarkCommand_Description;

	public string Name => Strings.ConnectionMarkCommand_Name;

	public bool Enabled => Common.FocusedCFCEditor?.CanConnectionMark ?? false;

	public Icon SmallIcon => ((IEngine)APEnvironment.Engine).ResourceManager.GetIcon(GetType(), "_3S.CoDeSys.CFCEditor.Resources.ConnectionMarkSmall.ico");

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
			if (Common.FocusedCFCEditor != null)
			{
				return Enabled;
			}
			return false;
		}
		if (Common.IsEditingCFCObject)
		{
			return Enabled;
		}
		return false;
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
		Common.FocusedCFCEditor?.ConnectionMark();
	}

	public void AddedToUI()
	{
	}

	public void RemovedFromUI()
	{
	}
}

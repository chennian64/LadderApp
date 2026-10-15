using System;
using System.Drawing;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Commands;
using _3S.CoDeSys.Core.Components;

namespace _3S.CoDeSys.CFCEditor;

[TypeGuid("{89B3DF8C-9456-4B60-A1DC-36EB3A1AE2FF}")]
public class UnlockConnectionCommand : IStandardCommand, ICommand
{
	private static readonly string[] BATCH_COMMAND = new string[2] { "cfc", "unlockconnection" };

	public Guid Category => CFCCommandCategory.TypeGuid;

	public string Name => Strings.UnlockConnection_Name;

	public string Description => Strings.UnlockConnection_Description;

	public string ToolTipText => Name;

	public Icon SmallIcon
	{
		get
		{
			try
			{
				Bitmap bitmap = ((IEngine)APEnvironment.Engine).ResourceManager.GetBitmap(GetType(), "_3S.CoDeSys.CFCEditor.Resources.PadlockOpen.png");
				bitmap.MakeTransparent();
				return Icon.FromHandle(bitmap.GetHicon());
			}
			catch (Exception)
			{
				return null;
			}
		}
	}

	public Icon LargeIcon => SmallIcon;

	public bool Enabled => Common.FocusedCFCEditor?.CanUnlockConnections ?? false;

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
		Common.FocusedCFCEditor?.UnlockConnections();
	}
}

using System;
using System.Drawing;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Commands;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.OnlineHelp;

namespace _3S.CoDeSys.CFCEditor;

[TypeGuid("{67E38578-22CA-42a3-A6CD-DE9D32B71362}")]
[AssociatedOnlineHelpTopic("codesys.chm::/_cds_cmd_cfc_en_eno.htm")]
[AssociatedOnlineHelpTopic("core.CFCEditor.CFC.chm::/en_eno_cfc.htm")]
public class EnEnoCommand : IToggleCommand, ICommand
{
	private static readonly string[] BATCH_COMMAND = new string[2] { "cfc", "eneno" };

	public bool RadioCheck => false;

	public bool Checked => Common.FocusedCFCEditor?.IsEnEno ?? false;

	public string ToolTipText => Name;

	public Icon LargeIcon => SmallIcon;

	public string Description => Strings.EnEnoCommand_Description;

	public string Name => Strings.EnEnoCommand_Name;

	public bool Enabled => Common.FocusedCFCEditor?.CanEnEno ?? false;

	public Icon SmallIcon => ((IEngine)APEnvironment.Engine).ResourceManager.GetIcon(GetType(), "_3S.CoDeSys.CFCEditor.Resources.EnEnoSmall.ico");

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
		Common.FocusedCFCEditor?.EnEno();
	}

	public void AddedToUI()
	{
	}

	public void RemovedFromUI()
	{
	}
}

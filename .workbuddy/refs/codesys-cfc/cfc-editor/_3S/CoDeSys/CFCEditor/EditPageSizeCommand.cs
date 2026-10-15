using System;
using System.Drawing;
using System.Windows.Forms;
using _3S.CoDeSys.Core.Commands;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.OnlineHelp;

namespace _3S.CoDeSys.CFCEditor;

[TypeGuid("{26D06A2D-442E-42A1-AF76-0343579319CC}")]
[AssociatedOnlineHelpTopic("codesys.chm::/_cds_cmd_cfc_edit_page_size.htm")]
[AssociatedOnlineHelpTopic("core.CFCEditor.CFC.chm::/edit_page_size.htm")]
public class EditPageSizeCommand : IStandardCommand, ICommand
{
	private static readonly string[] BATCH_COMMAND = new string[2] { "cfc", "editpagesize" };

	public Guid Category => CFCCommandCategory.TypeGuid;

	public string Name => Strings.EditPageSizeCommand_Name;

	public string Description => Strings.EditPageSizeCommand_Description;

	public string ToolTipText => Name;

	public Icon SmallIcon => null;

	public Icon LargeIcon => null;

	public bool Enabled => Common.FocusedCFCEditor?.CanEditPageSize ?? false;

	public string[] BatchCommand => BATCH_COMMAND;

	public string[] CreateBatchArguments()
	{
		Common.FocusedCFCEditor.GetCurrentPageSize(out var pageSize, out var marginWidth);
		EditPageSizeDialog editPageSizeDialog = new EditPageSizeDialog();
		editPageSizeDialog.Initialize(pageSize, marginWidth);
		if (editPageSizeDialog.ShowDialog((IWin32Window)APEnvironment.FrameForm) != DialogResult.OK)
		{
			return null;
		}
		return new string[4]
		{
			editPageSizeDialog.PageSize.Width.ToString(),
			editPageSizeDialog.PageSize.Height.ToString(),
			editPageSizeDialog.MarginWidth.ToString(),
			editPageSizeDialog.SetAsDefault.ToString()
		};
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
		//IL_001e: Unknown result type (might be due to invalid IL or missing references)
		//IL_0034: Unknown result type (might be due to invalid IL or missing references)
		//IL_0062: Unknown result type (might be due to invalid IL or missing references)
		//IL_0088: Unknown result type (might be due to invalid IL or missing references)
		if (arguments == null)
		{
			throw new ArgumentNullException("arguments");
		}
		if (arguments.Length < 4)
		{
			throw new BatchTooFewArgumentsException(BatchCommand, arguments.Length, 3);
		}
		if (arguments.Length > 4)
		{
			throw new BatchTooManyArgumentsException(BatchCommand, arguments.Length, 3);
		}
		int[] array = new int[3];
		for (int i = 0; i < 3; i++)
		{
			if (!int.TryParse(arguments[i], out array[i]))
			{
				throw new BatchWrongArgumentTypeException(BatchCommand, i, "int");
			}
		}
		if (!bool.TryParse(arguments[3], out var result))
		{
			throw new BatchWrongArgumentTypeException(BatchCommand, 3, "bool");
		}
		Common.FocusedCFCEditor?.SetCurrentPageSize(new Size(array[0], array[1]), array[2]);
		if (result)
		{
			OptionsHelper.DefaultPageWidth = array[0];
			OptionsHelper.DefaultPageHeight = array[1];
			OptionsHelper.DefaultMarginWidth = array[2];
		}
	}
}

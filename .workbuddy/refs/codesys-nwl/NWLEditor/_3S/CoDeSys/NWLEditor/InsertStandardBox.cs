using System;
using System.Drawing;
using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.Core.Commands;
using _3S.CoDeSys.NWLObject;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.NWLEditor;

public abstract class InsertStandardBox : BaseNetworkCommand, IHasConditionalVisibility
{
	public abstract string BoxName { get; }

	public override string Name => string.Format(Strings.InsertCustomBoxCommand_Name, BoxName);

	public string Description => string.Format(Strings.InsertCustomBoxCommand_Description, BoxName);

	public override Pos OptionalPositionArgument
	{
		get
		{
			//IL_0012: Unknown result type (might be due to invalid IL or missing references)
			NWLEditor focusedNWLEditor = Common.FocusedNWLEditor;
			if (focusedNWLEditor != null && !focusedNWLEditor.IsOnline && (int)base.Mode == 0)
			{
				GfxCell focusedCell = focusedNWLEditor.FocusedCell;
				if (focusedCell is NWLNavigationConnectorCell)
				{
					return (focusedCell as NWLNavigationConnectorCell).Position;
				}
			}
			return Pos.Left;
		}
	}

	public override bool Enabled
	{
		get
		{
			//IL_0009: Unknown result type (might be due to invalid IL or missing references)
			//IL_000e: Unknown result type (might be due to invalid IL or missing references)
			//IL_000f: Unknown result type (might be due to invalid IL or missing references)
			//IL_0012: Unknown result type (might be due to invalid IL or missing references)
			//IL_0014: Invalid comparison between Unknown and I4
			if (base.Enabled)
			{
				NWLDisplayMode mode = base.Mode;
				if (((int)mode == 0 || (int)mode == 1) && ((base.Cell is NWLNetworkCell && (((NWLNetworkCell)base.Cell).HiddenInsertion & Pos.End) == 0) || (base.Cell is NWLContactCell && ((NWLContactCell)base.Cell).NoDropBoxes) || (base.Cell is AbstractNWLConnectorCell && ((AbstractNWLConnectorCell)base.Cell).AcceptsBox)))
				{
					return true;
				}
			}
			return false;
		}
	}

	public override Icon SmallIcon => Icons.NWLBoxCustomSmall;

	public virtual bool Hidden => true;

	public override string[] CreateBatchArguments()
	{
		NWLEditor focusedNWLEditor = Common.FocusedNWLEditor;
		if (focusedNWLEditor != null)
		{
			LList<string> lList = new LList<string>();
			lList.Add(null);
			lList.Add(BoxName);
			lList.Add("???");
			lList.Add("2");
			lList.Add(OptionalPositionArgument.ToString());
			return focusedNWLEditor.GetSelectionAsArgument(lList);
		}
		return null;
	}

	public override void ExecuteBatchSpecific(NWLEditor editor, string[] arguments)
	{
		//IL_0019: Unknown result type (might be due to invalid IL or missing references)
		if (arguments == null)
		{
			throw new ArgumentNullException("arguments");
		}
		if (arguments.Length < 6)
		{
			throw new BatchTooFewArgumentsException(arguments, arguments.Length, 6);
		}
		if (arguments[1] != null)
		{
			editor.TryToInsertPlaceholderOrLibrary(arguments[0], bSystemLibrary: false);
		}
		string[] array = new string[arguments.Length - 1];
		Array.Copy(arguments, 1, array, 0, array.Length);
		editor.InsertBox(array);
	}
}

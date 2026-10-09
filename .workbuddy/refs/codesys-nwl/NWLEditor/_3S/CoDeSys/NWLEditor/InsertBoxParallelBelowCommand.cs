using System.Collections.Generic;
using System.Drawing;
using System.Linq;
using _3S.CoDeSys.Core.Commands;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.OnlineHelp;

namespace _3S.CoDeSys.NWLEditor;

[TypeGuid("{01F3425E-F0D3-4F45-BE69-1228A9F2219A}")]
[AssociatedOnlineHelpTopic("codesys.chm::/_cds_cmd_ld_insert_box_parallel_below.htm")]
public class InsertBoxParallelBelowCommand : BaseNetworkCommand, IStandardCommand, ICommand
{
	private static readonly string[] BATCH_COMMAND = new string[2] { "network", "insertboxparallel" };

	public string[] BatchCommand => BATCH_COMMAND;

	public string Description => Strings.InsertBoxParallelBelowCommand_Description;

	public override string Name => Strings.InsertBoxParallelBelowCommand_Name;

	public override bool Enabled
	{
		get
		{
			//IL_0009: Unknown result type (might be due to invalid IL or missing references)
			if (base.Enabled && (int)base.Mode == 0 && _cell is NWLBoxCell && ((NWLBoxCell)_cell).AllowParallelBranch && base.Editor.GfxEdControl.SelectedCells.Count == 1)
			{
				return true;
			}
			return false;
		}
	}

	public override string OptionalModifierArgument => "0";

	public override string OptionalNameArgument => string.Empty;

	public override Pos OptionalPositionArgument => Pos.Down;

	public override Icon SmallIcon => Icons.NWLBoxParallelBelowSmall;

	public override bool IsVisible(bool bContextMenu)
	{
		//IL_001b: Unknown result type (might be due to invalid IL or missing references)
		if (Common.NWLEditorInFront == null)
		{
			return base.IsVisible(bContextMenu);
		}
		if ((!bContextMenu || Enabled) && (int)base.Mode == 0)
		{
			if (bContextMenu)
			{
				return Common.FocusedNWLEditor != null;
			}
			return true;
		}
		return false;
	}

	public override void ExecuteBatchSpecific(NWLEditor editor, string[] arguments)
	{
		editor.InsertParallel(arguments);
	}

	public override string[] CreateBatchArguments()
	{
		return Enumerable.ToArray(new List<string>(base.CreateBatchArguments()) { "EmptyBox" });
	}
}

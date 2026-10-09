using System.Drawing;
using _3S.CoDeSys.Core.Commands;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.OnlineHelp;
using _3S.CoDeSys.NWLObject;

namespace _3S.CoDeSys.NWLEditor;

[TypeGuid("{C88FCE6E-76B5-41d3-982D-07E7AEABFFF5}")]
[AssociatedOnlineHelpTopic("codesys.chm::/_cds_cmd_fbd_ld_il_repair_pou.htm")]
[AssociatedOnlineHelpTopic("core.NWLEditor.FBDLD.chm::/Repair_parameters.htm")]
public class RepairCommand : BaseNetworkCommand, IStandardCommand, ICommand
{
	private static readonly string[] BATCH_COMMAND = new string[2] { "network", "repair" };

	public string Description => Strings.RepairCommand_Description;

	public override string Name => Strings.RepairCommand_Name;

	public override Icon SmallIcon => Icons.NWLRepairSmall;

	public string[] BatchCommand => BATCH_COMMAND;

	public override bool IsVisible(bool bContextMenu)
	{
		INWLImplementationObject editedNWLObject = Common.EditedNWLObject;
		if (editedNWLObject != null && editedNWLObject is IConsistent)
		{
			return !((IConsistent)((editedNWLObject is IConsistent) ? editedNWLObject : null)).IsConsistent;
		}
		return base.IsVisible(bContextMenu);
	}

	public override void ExecuteBatchSpecific(NWLEditor editor, string[] arguments)
	{
		editor.Repair(arguments);
	}
}

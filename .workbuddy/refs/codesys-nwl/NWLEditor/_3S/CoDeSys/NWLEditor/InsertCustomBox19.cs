using System.Drawing;
using _3S.CoDeSys.Core.Commands;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.OnlineHelp;

namespace _3S.CoDeSys.NWLEditor;

[TypeGuid("{E5EB885D-1461-45c3-84BB-CD73E5CACAFB}")]
[AssociatedOnlineHelpTopic("codesys.chm::/_cds_cmd_fbd_ld_il_insert_box.htm")]
[AssociatedOnlineHelpTopic("core.nwleditor.fbdld.chm::/insert_box.htm")]
public class InsertCustomBox19 : InsertStandardBox, IStandardCommand, ICommand
{
	private static readonly string[] BATCH_COMMAND = new string[2] { "network", "insertcustombox19" };

	public override string BoxName => "R_TRIG";

	public override Icon SmallIcon => Icons.NWLRtrigSmall;

	public string[] BatchCommand => BATCH_COMMAND;

	public override bool Hidden => false;

	public override string[] CreateBatchArguments()
	{
		string[] array = base.CreateBatchArguments();
		array[0] = "#Standard : Standard, * (System)";
		return array;
	}
}

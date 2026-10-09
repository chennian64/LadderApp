using System.Drawing;
using _3S.CoDeSys.Core.Commands;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.OnlineHelp;

namespace _3S.CoDeSys.NWLEditor;

[TypeGuid("{00B6DDB3-C26D-4034-A42C-6FE999305614}")]
[AssociatedOnlineHelpTopic("codesys.chm::/_cds_cmd_fbd_ld_il_insert_box.htm")]
[AssociatedOnlineHelpTopic("core.nwleditor.fbdld.chm::/insert_box.htm")]
public class InsertCustomBox13 : InsertStandardBox, IStandardCommand, ICommand
{
	private static readonly string[] BATCH_COMMAND = new string[2] { "network", "insertcustombox13" };

	public override string BoxName => "CTD";

	public override Icon SmallIcon => Icons.NWLCtdSmall;

	public string[] BatchCommand => BATCH_COMMAND;

	public override bool Hidden => false;

	public override string[] CreateBatchArguments()
	{
		string[] array = base.CreateBatchArguments();
		array[0] = "#Standard : Standard, * (System)";
		return array;
	}
}

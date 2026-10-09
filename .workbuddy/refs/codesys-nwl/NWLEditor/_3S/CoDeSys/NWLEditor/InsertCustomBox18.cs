using System.Drawing;
using _3S.CoDeSys.Core.Commands;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.OnlineHelp;

namespace _3S.CoDeSys.NWLEditor;

[TypeGuid("{9E917516-CA6B-499b-83DD-5B3F82A09AE4}")]
[AssociatedOnlineHelpTopic("codesys.chm::/_cds_cmd_fbd_ld_il_insert_box.htm")]
[AssociatedOnlineHelpTopic("core.nwleditor.fbdld.chm::/insert_box.htm")]
public class InsertCustomBox18 : InsertStandardBox, IStandardCommand, ICommand
{
	private static readonly string[] BATCH_COMMAND = new string[2] { "network", "insertcustombox18" };

	public override string BoxName => "F_TRIG";

	public override Icon SmallIcon => Icons.NWLFtrigSmall;

	public string[] BatchCommand => BATCH_COMMAND;

	public override bool Hidden => false;

	public override string[] CreateBatchArguments()
	{
		string[] array = base.CreateBatchArguments();
		array[0] = "#Standard : Standard, * (System)";
		return array;
	}
}

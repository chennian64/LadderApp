using System.Drawing;
using _3S.CoDeSys.Core.Commands;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.OnlineHelp;

namespace _3S.CoDeSys.NWLEditor;

[TypeGuid("{79CDBF56-BB69-4c8c-A5CD-7FBEB0F25505}")]
[AssociatedOnlineHelpTopic("codesys.chm::/_cds_cmd_fbd_ld_il_insert_box.htm")]
[AssociatedOnlineHelpTopic("core.nwleditor.fbdld.chm::/insert_box.htm")]
public class InsertCustomBox17 : InsertStandardBox, IStandardCommand, ICommand
{
	private static readonly string[] BATCH_COMMAND = new string[2] { "network", "insertcustombox17" };

	public override string BoxName => "TP";

	public override Icon SmallIcon => Icons.NWLTpSmall;

	public string[] BatchCommand => BATCH_COMMAND;

	public override bool Hidden => false;

	public override string[] CreateBatchArguments()
	{
		string[] array = base.CreateBatchArguments();
		array[0] = "#Standard : Standard, * (System)";
		return array;
	}
}

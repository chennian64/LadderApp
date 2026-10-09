using System.Drawing;
using _3S.CoDeSys.Core.Commands;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.OnlineHelp;

namespace _3S.CoDeSys.NWLEditor;

[TypeGuid("{06E97D7F-15D7-4d95-A80C-DA4479909D1E}")]
[AssociatedOnlineHelpTopic("codesys.chm::/_cds_cmd_fbd_ld_il_insert_box.htm")]
[AssociatedOnlineHelpTopic("core.nwleditor.fbdld.chm::/insert_box.htm")]
public class InsertCustomBox10 : InsertStandardBox, IStandardCommand, ICommand
{
	private static readonly string[] BATCH_COMMAND = new string[2] { "network", "insertcustombox10" };

	public override string BoxName => "SR";

	public override Icon SmallIcon => Icons.NWLSrSmall;

	public string[] BatchCommand => BATCH_COMMAND;

	public override bool Hidden => false;

	public override string[] CreateBatchArguments()
	{
		string[] array = base.CreateBatchArguments();
		array[0] = "#Standard : Standard, * (System)";
		return array;
	}
}

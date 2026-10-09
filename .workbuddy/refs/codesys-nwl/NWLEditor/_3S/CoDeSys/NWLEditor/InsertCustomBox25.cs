using _3S.CoDeSys.Core.Commands;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.OnlineHelp;

namespace _3S.CoDeSys.NWLEditor;

[TypeGuid("{903B5B63-BE4A-4653-B6E5-5BB1B3091EBA}")]
[AssociatedOnlineHelpTopic("codesys.chm::/_cds_cmd_fbd_ld_il_insert_box.htm")]
[AssociatedOnlineHelpTopic("core.nwleditor.fbdld.chm::/insert_box.htm")]
public class InsertCustomBox25 : InsertStandardBox, IStandardCommand, ICommand
{
	private static readonly string[] BATCH_COMMAND = new string[2] { "network", "insertcustombox25" };

	public override string BoxName => "CustomBox25";

	public string[] BatchCommand => BATCH_COMMAND;
}

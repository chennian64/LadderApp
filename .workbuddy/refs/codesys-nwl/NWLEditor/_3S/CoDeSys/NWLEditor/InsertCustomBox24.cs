using _3S.CoDeSys.Core.Commands;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.OnlineHelp;

namespace _3S.CoDeSys.NWLEditor;

[TypeGuid("{59C4D9D8-687D-42c0-AD7C-B8CC23BB9184}")]
[AssociatedOnlineHelpTopic("codesys.chm::/_cds_cmd_fbd_ld_il_insert_box.htm")]
[AssociatedOnlineHelpTopic("core.nwleditor.fbdld.chm::/insert_box.htm")]
public class InsertCustomBox24 : InsertStandardBox, IStandardCommand, ICommand
{
	private static readonly string[] BATCH_COMMAND = new string[2] { "network", "insertcustombox24" };

	public override string BoxName => "CustomBox24";

	public string[] BatchCommand => BATCH_COMMAND;
}

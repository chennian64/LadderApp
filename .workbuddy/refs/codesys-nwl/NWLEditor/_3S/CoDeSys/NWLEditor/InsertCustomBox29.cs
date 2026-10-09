using _3S.CoDeSys.Core.Commands;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.OnlineHelp;

namespace _3S.CoDeSys.NWLEditor;

[TypeGuid("{3D0FD931-0DA6-4198-9BA9-C9259D483F5E}")]
[AssociatedOnlineHelpTopic("codesys.chm::/_cds_cmd_fbd_ld_il_insert_box.htm")]
[AssociatedOnlineHelpTopic("core.nwleditor.fbdld.chm::/insert_box.htm")]
public class InsertCustomBox29 : InsertStandardBox, IStandardCommand, ICommand
{
	private static readonly string[] BATCH_COMMAND = new string[2] { "network", "insertcustombox29" };

	public override string BoxName => "CustomBox29";

	public string[] BatchCommand => BATCH_COMMAND;
}

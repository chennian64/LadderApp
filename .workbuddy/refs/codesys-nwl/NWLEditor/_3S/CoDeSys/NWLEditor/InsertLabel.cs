using System.Drawing;
using _3S.CoDeSys.Core.Commands;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.OnlineHelp;

namespace _3S.CoDeSys.NWLEditor;

[TypeGuid("{E37FC81A-2694-408e-AEA7-95A6440346DA}")]
[AssociatedOnlineHelpTopic("codesys.chm::/_cds_cmd_fbd_ld_il_insert_label.htm")]
[AssociatedOnlineHelpTopic("core.NWLEditor.FBDLD.chm::/Insert_label.htm")]
public class InsertLabel : BaseNetworkCommand, IStandardCommand, ICommand
{
	private static readonly string[] BATCH_COMMAND = new string[2] { "network", "insertlabel" };

	public string Description => Strings.InsertLabelCommand_Description;

	public override string Name => Strings.InsertLabelCommand_Name;

	public override Icon SmallIcon => Icons.NWLLabelSmall;

	public override bool Enabled
	{
		get
		{
			//IL_002a: Unknown result type (might be due to invalid IL or missing references)
			//IL_0030: Invalid comparison between Unknown and I4
			if (base.Enabled)
			{
				if (base.Editor.Adapter.IsSafetyBasicPOUObject)
				{
					return false;
				}
				if (!(_cell is NWLNetworkCell))
				{
					return (int)base.Mode == 2;
				}
				return true;
			}
			return false;
		}
	}

	public string[] BatchCommand => BATCH_COMMAND;

	public override void ExecuteBatchSpecific(NWLEditor editor, string[] arguments)
	{
		editor.InsertLabel(arguments);
	}
}

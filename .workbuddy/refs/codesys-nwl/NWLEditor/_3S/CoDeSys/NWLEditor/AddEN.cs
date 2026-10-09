using System.Drawing;
using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.Core.Commands;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.OnlineHelp;

namespace _3S.CoDeSys.NWLEditor;

[TypeGuid("{C149BB3A-494F-48fa-A3BB-0DE28140FBE8}")]
[AssociatedOnlineHelpTopic("codesys.chm::/_cds_cmd_fbd_ld_il_insert_box_with_en_eno.htm")]
[AssociatedOnlineHelpTopic("core.NWLEditor.FBDLD.chm::/en_eno.htm")]
public class AddEN : BaseNetworkCommand, IToggleCommand, ICommand, IHasConditionalVisibility
{
	private static readonly string[] BATCH_COMMAND = new string[2] { "network", "adden" };

	public string Description => Strings.AddENCommand_Description;

	public override string Name => Strings.AddENCommand_Name;

	public override Icon SmallIcon => Icons.NWLAddENSmall;

	public override bool Enabled
	{
		get
		{
			if (base.Enabled && APEnvironment.Engine.OEMCustomization.HasValue("NWL", "EnableToggleEnEnoCommand") && APEnvironment.Engine.OEMCustomization.GetBoolValue("NWL", "EnableToggleEnEnoCommand"))
			{
				return _cell is NWLBoxCell;
			}
			return false;
		}
	}

	public string[] BatchCommand => BATCH_COMMAND;

	public bool Checked
	{
		get
		{
			if (Common.FocusedNWLEditor != null && _cell is NWLBoxCell)
			{
				bool flag = false;
				bool flag2 = false;
				foreach (GfxCell cell in _cell.Cells)
				{
					flag = flag || (cell is NWLTextCell && cell.Text == "EN");
					flag2 = flag2 || (cell is NWLTextCell && cell.Text == "ENO");
				}
				return flag && flag2;
			}
			return false;
		}
	}

	public bool RadioCheck => false;

	public bool Hidden
	{
		get
		{
			if (APEnvironment.Engine.OEMCustomization.HasValue("NWL", "EnableToggleEnEnoCommand") && APEnvironment.Engine.OEMCustomization.GetBoolValue("NWL", "EnableToggleEnEnoCommand"))
			{
				return false;
			}
			return true;
		}
	}

	public override bool IsVisible(bool bContextMenu)
	{
		//IL_0010: Unknown result type (might be due to invalid IL or missing references)
		//IL_0016: Invalid comparison between Unknown and I4
		if (Common.NWLEditorInFront == null)
		{
			return base.IsVisible(bContextMenu);
		}
		if ((int)base.Mode != 2)
		{
			return Enabled;
		}
		return false;
	}

	public override void ExecuteBatchSpecific(NWLEditor editor, string[] arguments)
	{
		editor.AddEN(arguments);
	}
}

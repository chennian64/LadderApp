using System;
using System.Drawing;
using _3S.CoDeSys.Core.Commands;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.OnlineHelp;

namespace _3S.CoDeSys.SFCEditor;

[TypeGuid("{F0830A30-CC43-4de5-AC6A-2E0462076FAA}")]
[AssociatedOnlineHelpTopic("codesys.chm::/_cds_cmd_sfc_insert_action_association_after.htm")]
[AssociatedOnlineHelpTopic("core.SFCEditor.SFC.chm::/Insert_action_association_after.htm")]
public class InsertActionAssociationAfterCommand : BaseSFCCommand, IStandardCommand, ICommand
{
	private static readonly string[] BATCH_COMMAND = new string[2] { "sfc", "insertactionassociationafter" };

	public string Description => Strings.GetString("Command.InsertActionAssociationAfter.Description");

	public override string Name => Strings.GetString("Command.InsertActionAssociationAfter.Name");

	public override bool Enabled
	{
		get
		{
			if (base.Enabled)
			{
				SFCEditor focusedSFCEditor = Common.FocusedSFCEditor;
				if (focusedSFCEditor != null)
				{
					return focusedSFCEditor.InsertActionAssociationEnabled(bAfter: true);
				}
			}
			return false;
		}
	}

	public override Icon SmallIcon => Strings.GetIcon("InsertActionAssociationAfter.ico");

	public string[] BatchCommand => BATCH_COMMAND;

	public void ExecuteBatch(string[] arguments)
	{
		//IL_0012: Unknown result type (might be due to invalid IL or missing references)
		//IL_0034: Unknown result type (might be due to invalid IL or missing references)
		if (APEnvironment.Engine.Frame == null)
		{
			throw new BatchInteractiveException(BatchCommand);
		}
		if (arguments == null)
		{
			throw new ArgumentNullException("arguments");
		}
		if (arguments.Length != 0)
		{
			throw new BatchTooManyArgumentsException(BatchCommand, arguments.Length, 0);
		}
		Common.FocusedSFCEditor?.InsertActionAssociation(bAfter: true);
	}
}

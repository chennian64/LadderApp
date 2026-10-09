using System.Drawing;
using _3S.CoDeSys.Core.Commands;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.NWLEditor;

[TypeGuid("{1675E063-0EB0-400c-9D13-EB22410ABCC3}")]
public class ChangeText : BaseNetworkCommand, IStandardCommand, ICommand, IHasConditionalVisibility
{
	private static readonly string[] BATCH_COMMAND = new string[2] { "network", "changetext" };

	public string Description => Strings.ChangeTextCommand_Description;

	public override string Name => Strings.ChangeTextCommand_Name;

	public override Icon SmallIcon => Icons.NWLChangeTextSmall;

	public string[] BatchCommand => BATCH_COMMAND;

	public bool Hidden => true;

	public override bool IsVisible(bool bContextMenu)
	{
		return false;
	}

	public override void ExecuteBatchSpecific(NWLEditor editor, string[] arguments)
	{
		if (editor != null)
		{
			LList<string> lList = new LList<string>();
			lList.Add(arguments[0]);
			editor.GetSelectionAsArgument(lList);
			editor.ChangeText(lList.ToArray());
		}
	}
}

using System.Drawing;
using System.Windows.Forms;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.Options;

namespace _3S.CoDeSys.CFCEditor;

[TypeGuid("{81F76C90-BDAD-4f44-A345-2C4EB9A3AA68}")]
public class OptionEditor : IOptionEditor
{
	public OptionRoot OptionRoot => (OptionRoot)4;

	public string Name => Strings.OptionEditor_Name;

	public string Description => Strings.OptionEditor_Description;

	public Icon SmallIcon => ((IEngine)APEnvironment.Engine).ResourceManager.GetIcon(GetType(), "_3S.CoDeSys.CFCEditor.Resources.CFCSmall.ico");

	public Icon LargeIcon => SmallIcon;

	public Control CreateControl()
	{
		return new OptionControl();
	}

	public bool Save(Control control, ref string stMessage, ref Control failedControl)
	{
		((OptionControl)control).Save();
		return true;
	}
}

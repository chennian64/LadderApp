using System.Drawing;
using System.Windows.Forms;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.Options;

namespace _3S.CoDeSys.SFCEditor;

[TypeGuid("{8343B45C-CACD-41a9-9D83-1BDFCEF602EF}")]
public class OptionEditor : IOptionEditor
{
	public OptionRoot OptionRoot => (OptionRoot)4;

	public Icon LargeIcon => SmallIcon;

	public string Description => Strings.GetString("OptionEditor.Description");

	public string Name => Strings.GetString("OptionEditor.Name");

	public Icon SmallIcon => APEnvironment.Engine.ResourceManager.GetIcon(GetType(), "_3S.CoDeSys.SFCEditor.Resources.SFCSmall.ico");

	public Control CreateControl()
	{
		return new OptionControl();
	}

	public bool Save(Control control, ref string stMessage, ref Control failedControl)
	{
		return ((OptionControl)control).Save(ref stMessage, ref failedControl);
	}
}

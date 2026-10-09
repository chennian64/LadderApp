using System.Drawing;
using System.Windows.Forms;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.Options;

namespace _3S.CoDeSys.SFCObject;

[TypeGuid("{1E48959A-7867-4ec7-AF80-DB53715C1D2B}")]
public class OptionEditor : IOptionEditor
{
	public OptionRoot OptionRoot => (OptionRoot)0;

	public Icon LargeIcon => SmallIcon;

	public string Description => Strings.GetString("OptionEditor.Description");

	public string Name => Strings.GetString("OptionEditor.Name");

	public Icon SmallIcon => Strings.GetIcon("SFCSmall.ico");

	public Control CreateControl()
	{
		return new OptionControl();
	}

	public bool Save(Control control, ref string stMessage, ref Control failedControl)
	{
		return ((OptionControl)control).Save(ref stMessage, ref failedControl);
	}
}

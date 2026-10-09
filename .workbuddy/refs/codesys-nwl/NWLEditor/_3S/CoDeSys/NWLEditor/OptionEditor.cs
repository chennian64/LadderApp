using System.Drawing;
using System.Windows.Forms;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.Options;

namespace _3S.CoDeSys.NWLEditor;

[TypeGuid("{F3EC30DF-47E2-4c3e-8011-D79D961D8D25}")]
public class OptionEditor : IOptionEditor
{
	public OptionRoot OptionRoot => (OptionRoot)4;

	public Icon LargeIcon => SmallIcon;

	public string Description => AdStrings.OptionEditorDescription;

	public string Name => AdStrings.OptionEditorName;

	public Icon SmallIcon => Ad.OptionEditorIcon;

	public Control CreateControl()
	{
		return new OptionControl();
	}

	public bool Save(Control control, ref string stMessage, ref Control failedControl)
	{
		return ((OptionControl)control).Save(ref stMessage, ref failedControl);
	}
}

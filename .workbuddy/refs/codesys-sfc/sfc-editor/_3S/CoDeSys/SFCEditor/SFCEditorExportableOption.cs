using System.Collections.Generic;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.Options;

namespace _3S.CoDeSys.SFCEditor;

[TypeGuid("{CC1E28E8-989C-4CE7-8461-23023DFA3A8F}")]
public class SFCEditorExportableOption : IExportableOption
{
	private static readonly string[] PATH = new string[1] { OptionsHelper.SUB_KEY };

	public string Name => Strings.GetString("ExportableOption_SFCEditor");

	public IEnumerable<string> Path => PATH;

	public OptionRoot Root => (OptionRoot)4;
}

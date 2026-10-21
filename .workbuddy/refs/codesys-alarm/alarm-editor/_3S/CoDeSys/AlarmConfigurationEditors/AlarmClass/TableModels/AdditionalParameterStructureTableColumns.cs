using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.Core.Components;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmClass.TableModels;

[TypeGuid("{9E4E9614-3019-4322-9C49-B4678825303B}")]
internal sealed class AdditionalParameterStructureTableColumns : IAdditionalParameterStructureColumnLookup
{
	internal const int COLIDX_LVALUE = 0;

	internal const int COLIDX_TYPE = 1;

	internal const int COLIDX_MANDATORY = 2;

	internal const int COLIDX_RVALUE = 3;

	public int GetColumnIndex(AdditionalParameterStructureProperty prop)
	{
		//IL_0002: Unknown result type (might be due to invalid IL or missing references)
		//IL_0004: Unknown result type (might be due to invalid IL or missing references)
		//IL_001a: Expected I4, but got Unknown
		int num = 0;
		return (prop - 1) switch
		{
			0 => 0, 
			2 => 1, 
			1 => 3, 
			3 => 2, 
			_ => -1, 
		};
	}

	public AdditionalParameterStructureProperty GetProperty(int iColumnIndex)
	{
		//IL_0001: Unknown result type (might be due to invalid IL or missing references)
		//IL_001b: Unknown result type (might be due to invalid IL or missing references)
		//IL_001f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0027: Unknown result type (might be due to invalid IL or missing references)
		//IL_0023: Unknown result type (might be due to invalid IL or missing references)
		//IL_002c: Unknown result type (might be due to invalid IL or missing references)
		//IL_002b: Unknown result type (might be due to invalid IL or missing references)
		AdditionalParameterStructureProperty val = (AdditionalParameterStructureProperty)0;
		return (AdditionalParameterStructureProperty)(iColumnIndex switch
		{
			0 => 1, 
			1 => 3, 
			3 => 2, 
			2 => 4, 
			_ => 0, 
		});
	}
}

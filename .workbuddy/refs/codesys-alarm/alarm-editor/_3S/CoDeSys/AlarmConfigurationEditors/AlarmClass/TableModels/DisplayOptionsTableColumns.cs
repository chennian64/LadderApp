using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.Core.Components;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmClass.TableModels;

[TypeGuid("{78FEDBF2-B42F-4351-BB23-FA13E6FDB3A5}")]
internal sealed class DisplayOptionsTableColumns : IDisplayOptionsColumnLookup
{
	internal const int COLIDX_STATE = 0;

	internal const int COLIDX_FONT = 1;

	internal const int COLIDX_BACKGROUND_COLOR = 2;

	internal const int COLIDX_BITMAP = 3;

	internal const int COLIDX_TRANSPARENT = 4;

	internal const int COLIDX_TRANSPARENT_COLOR = 5;

	public int GetColumnIndex(DisplayOptionsProperty prop)
	{
		//IL_0002: Unknown result type (might be due to invalid IL or missing references)
		//IL_0004: Unknown result type (might be due to invalid IL or missing references)
		//IL_0022: Expected I4, but got Unknown
		int num = 0;
		return (prop - 1) switch
		{
			0 => 0, 
			1 => 1, 
			2 => 2, 
			3 => 3, 
			4 => 4, 
			5 => 5, 
			_ => -1, 
		};
	}

	public DisplayOptionsProperty GetProperty(int iColumnIndex)
	{
		//IL_0001: Unknown result type (might be due to invalid IL or missing references)
		//IL_0023: Unknown result type (might be due to invalid IL or missing references)
		//IL_0027: Unknown result type (might be due to invalid IL or missing references)
		//IL_002b: Unknown result type (might be due to invalid IL or missing references)
		//IL_002f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0033: Unknown result type (might be due to invalid IL or missing references)
		//IL_0037: Unknown result type (might be due to invalid IL or missing references)
		//IL_003c: Unknown result type (might be due to invalid IL or missing references)
		//IL_003b: Unknown result type (might be due to invalid IL or missing references)
		DisplayOptionsProperty val = (DisplayOptionsProperty)0;
		return (DisplayOptionsProperty)(iColumnIndex switch
		{
			0 => 1, 
			1 => 2, 
			2 => 3, 
			3 => 4, 
			4 => 5, 
			5 => 6, 
			_ => 0, 
		});
	}
}

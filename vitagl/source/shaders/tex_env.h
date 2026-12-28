
const char *add_src =
R"(float4 texenv3(sampler2D tex, float2 texcoord, float4 prepass, float4 fragcol, float4 texenvcol) {
	float4 res = tex2D(tex, texcoord);
	res.rgb = clamp(res.rgb + prepass.rgb, 0.0, 1.0);
	res.a = res.a * prepass.a;
	return res;
}
)";

const char *blend_src =
R"(float4 texenv2(sampler2D tex, float2 texcoord, float4 prepass, float4 fragcol, float4 texenvcol) {
	float4 res = tex2D(tex, texcoord);
	res.rgb = lerp(prepass.rgb, texenvcol.rgb, res.rgb);
	res.a = res.a * prepass.a;
	return res;
}
)";

const char *decal_src =
R"(float4 texenv1(sampler2D tex, float2 texcoord, float4 prepass, float4 fragcol, float4 texenvcol) {
	float4 res = tex2D(tex, texcoord);
	res.rgb = lerp(prepass.rgb, res.rgb, res.a);
	res.a = prepass.a;
	return res;
}
)";

const char *modulate_src =
R"(float4 texenv0(sampler2D tex, float2 texcoord, float4 prepass, float4 fragcol, float4 texenvcol) {
	return tex2D(tex, texcoord) * prepass;
}
)";

const char *replace_src =
R"(float4 texenv4(sampler2D tex, float2 texcoord, float4 prepass, float4 fragcol, float4 texenvcol) {
	return tex2D(tex, texcoord);
}
)";

#ifndef DISABLE_TEXTURE_COMBINER

const char *calc_funcs[] = {
	"%s * %s",
	"%s + %s - 0.5f",
	"(%s * %s + %s * (1 - %s))",
	"%s + %s",
	"%s",
	"%s - %s",
	"4 * dot(%s - 0.5f, %s - 0.5f)",
};

const char *operands[] = {
	"texcol",
	"texenvcol",
	"fragcol",
	"prepass"
};

const char *op_modes[] = {
	"%s.rgb",
	"(1 - %s.rgb)",
	"%s.a",
	"(1 - %s.a)"
};

const char *combine_src =
R"(float4 texenv5%d(sampler2D tex, float2 texcoord, float4 prepass, float4 fragcol, float4 texenvcol) {
	float4 texcol = tex2D(tex, texcoord);
	float4 res;

	res.rgb = (%s) * %cpass%d_scale.x;
	res.a = (%s) * %cpass%d_scale.y;

	return clamp(res, 0.0f, 1.0f);
}
)";

const char *combine_dot3_rgba_src =
R"(float4 texenv5%d(sampler2D tex, float2 texcoord, float4 prepass, float4 fragcol, float4 texenvcol) {
	float4 texcol = tex2D(tex, texcoord);
	float4 res;

	float v = (%s);
	res.rgb = float3(v, v, v) * %cpass%d_scale.x;
	res.a = v * %cpass%d_scale.y;

	return clamp(res, 0.0f, 1.0f);
}
)";

#endif

#include "raylib.h"
#include "box2d/box2d.h"
#include <stdlib.h> 
#include <assert.h>
#define MAX_ENTITIES 256

typedef struct CircularEntity
{
	float radius;
	
} CircularEntity;

typedef struct RectangularEntity
{
	b2Vec2 AABBExtent;

} RectangularEntity;

typedef struct Player
{
	int score;
} Player;

typedef struct Pigs
{
	int toughness;
} Pigs;

typedef enum Mass
{
	MASS_STATIC,
	MASS_LIGHT,
	MASS_HEAVY
} Mass;

float DensityGravityScaleSetUp(Mass massType)
{
	switch (massType)
	{
	case MASS_STATIC:
		return 0.0f;
	case MASS_LIGHT:
		return 1.0f;
	case MASS_HEAVY:
		return 3.0f;
	default:
		return 1.0f; 
	}
}

typedef struct Entity
{
	b2BodyId bodyId;
	b2Vec2 extent;
	Texture texture;
	Color color;
	bool isActive;
	b2BodyDef bodyDef;
	Mass massType;
	union //babies first C union
	{
		CircularEntity circle;
		RectangularEntity rectangle;
	} shape;
	union
	{
		Player player;
		Pigs pigs;
	};
	void (*draw)(const struct Entity* entity); //void pointer to draw function
	void (*destroy)(struct Entity* entity); //void pointer to destroy function
	void (*clicked)(struct Entity* entity); //void pointer to clicked function	
	void (*on_hit)(struct Entity* entity); //void pointer to collided function
} Entity;
void DrawCircleEntity(const Entity* entity)
{
	DrawCircleV((Vector2) { b2Body_GetPosition(entity->bodyId).x, b2Body_GetPosition(entity->bodyId).y }, entity->shape.circle.radius, entity->color);
}

void DrawBoxEntity(const Entity* entity)
{
	const b2Vec2 extent = entity->shape.rectangle.AABBExtent;
	Rectangle rec = { b2Body_GetPosition(entity->bodyId).x, b2Body_GetPosition(entity->bodyId).y, extent.x * 2.0f, extent.y * 2.0f };
	Vector2 origin = { extent.x, extent.y };
	b2Rot rotation = b2Body_GetRotation(entity->bodyId);

	float degrees = b2Rot_GetAngle(rotation) * RAD2DEG;


	DrawRectanglePro(rec, origin, degrees, entity->color);
}

//Potentially Dumb, but I want to keep track of all the entities in one array for future use
//array of pointers to entities, initialized to NULL
// Relevant Articles I "Borrow" from (for personal use when I come back to this code in the future) but also maybe academic integrity?:
// 
//https://www.geeksforgeeks.org/c/dynamic-array-in-c/ 
//https://stackoverflow.com/questions/15397728/c-pointer-to-array-of-pointers-to-structures-allocation-deallocation-issues
//https://stackoverflow.com/questions/27423090/move-remove-an-element-in-one-array-into-another
//https://x.com/tsoding/status/1762386818861863039
//https://www.reddit.com/r/C_Programming/comments/1ife6cx/how_common_are_dynamic_arrays_in_c/



static Entity* entities[MAX_ENTITIES] = { 0 };
static int entityCount = 0;


void DestroyEntity(Entity* entity)
{
	if (entity == NULL)
		return;

	for (int i = 0; i < entityCount; i++)
	{
		if (entities[i] != entity)
			continue;

		if (b2Body_IsValid(entity->bodyId)) {
			b2DestroyBody(entity->bodyId);
		}

		// Shift remaining pointers down
		for (int j = i; j < entityCount - 1; j++)
		{
			entities[j] = entities[j + 1];
		}

		entityCount--;
		entities[entityCount] = NULL;

		free(entity);

		return;
	}
}
Entity* CreateEntity(void)
{
	if (entityCount >= MAX_ENTITIES)
		return NULL;

	Entity* entity = malloc(sizeof(Entity));

	if (entity == NULL)
		return NULL;

	*entity = (Entity){ 0 };

	entity->isActive = true;
	entity->destroy = DestroyEntity;

	entities[entityCount++] = entity;

	return entity;
}

void C_Remove_If(void) //I liked the C++ remove_if algorithm lol and wanted it still. T
{
	for (int i = entityCount - 1; i >= 0; i--)
	{
		Entity* entity = entities[i];

		if (!entity->isActive)
		{
			entity->destroy(entity);
		}
	}
}
//void DrawEntity(const Entity* entity)
//{
//	// The boxes were created centered on the bodies, but raylib draws textures starting at the top left corner.
//	// b2Body_GetWorldPoint gets the top left corner of the box accounting for rotation.
//	b2Vec2 p = b2Body_GetWorldPoint(entity->bodyId, (b2Vec2) { -entity->extent.x, -entity->extent.y });
//	b2Rot rotation = b2Body_GetRotation(entity->bodyId);
//	float radians = b2Rot_GetAngle(rotation);
//
//	Vector2 ps = {p.x, p.y};
//	DrawTextureEx(entity->texture, ps, RAD2DEG * radians, 1.0f, WHITE);
//
//	// I used these circles to ensure the coordinates are correct
//	//DrawCircleV(ps, 5.0f, BLACK);
//	//p = b2Body_GetWorldPoint(entity->bodyId, (b2Vec2){0.0f, 0.0f});
//	//ps = (Vector2){ p.x, p.y };
//	//DrawCircleV(ps, 5.0f, BLUE);
//	//p = b2Body_GetWorldPoint(entity->bodyId, (b2Vec2){ entity->extent.x, entity->extent.y });
//	//ps = (Vector2){ p.x, p.y };
//	//DrawCircleV(ps, 5.0f, RED);
//}

#define GROUND_COUNT 14
#define BOX_COUNT 10

int main(void)
{
	int width = 1920, height = 1080;
	InitWindow(width, height, "Angry Birds");

	SetTargetFPS(60);

	// 128 pixels per meter is a appropriate for this scene. The boxes are 128 pixels wide.
	float lengthUnitsPerMeter = 128.0f;
	b2SetLengthUnitsPerMeter(lengthUnitsPerMeter);

	b2WorldDef worldDef = b2DefaultWorldDef();

	// Realistic gravity is achieved by multiplying gravity by the length unit.
	worldDef.gravity.y = 9.8f * lengthUnitsPerMeter;
	b2WorldId worldId = b2CreateWorld(&worldDef);

	Texture groundTexture = LoadTexture("ground.png");
	Texture boxTexture = LoadTexture("box.png");

	Rectangle ground = { 0.0f, height - 100.0f, (float)width, 100.0f };


	b2Vec2 groundExtent = { ground.width / (2.0f * GROUND_COUNT), ground.height * 0.5f };
	b2Vec2 boxExtent = { 0.5f * boxTexture.width, 0.5f * boxTexture.height };

	// These polygons are centered on the origin and when they are added to a body they
	// will be centered on the body position.
	b2Polygon groundPolygon = b2MakeBox(groundExtent.x, groundExtent.y);
	b2Polygon boxPolygon = b2MakeBox(boxExtent.x, boxExtent.y);





	Entity groundEntities[GROUND_COUNT] = { 0 };
	for (int i = 0; i < GROUND_COUNT; ++i)
	{
		
		Entity* entity = CreateEntity();
		b2BodyDef bodyDef = b2DefaultBodyDef();
		bodyDef.position = (b2Pos){ (ground.x + (2.0f * i + 1.0f) * groundExtent.x), ground.y + groundExtent.y };
		
		// I used this rotation to test the world to screen transformation
		//bodyDef.rotation = b2MakeRot(0.25f * b2_pi * i);
		entity->massType = MASS_STATIC;
		bodyDef.type = entity->massType == MASS_STATIC ? b2_staticBody : b2_dynamicBody;
		entity->bodyId = b2CreateBody(worldId, &bodyDef);
		entity->shape.rectangle.AABBExtent = groundExtent;
		entity->texture = groundTexture;
		entity->draw = DrawBoxEntity;
		entity->color = DARKGREEN;
		b2ShapeDef shapeDef = b2DefaultShapeDef();
		b2CreatePolygonShape(entity->bodyId, &shapeDef, &groundPolygon);
	}

	Entity boxEntities[BOX_COUNT] = { 0 };
	int boxIndex = 0;
	for (int i = 0; i < 4; ++i)
	{
		float y = ground.y - 20.0f - boxExtent.y - 2.5f * i * boxExtent.y;

		for (int j = i; j < 4; ++j)
		{
			float x = 0.5f * width + (3.0f * j - i - 1.0f) * boxExtent.x;
			assert(boxIndex < BOX_COUNT);

			Entity* entity = CreateEntity();
			b2BodyDef bodyDef = b2DefaultBodyDef();
			entity->shape.rectangle.AABBExtent = boxExtent;
			entity->massType = MASS_LIGHT;
			bodyDef.type = entity->massType == MASS_STATIC ? b2_staticBody : b2_dynamicBody;
			bodyDef.position = (b2Vec2){ x, y };
			entity->bodyId = b2CreateBody(worldId, &bodyDef);
			entity->texture = boxTexture;
			entity->extent = boxExtent;
			entity->isActive = true;
			b2ShapeDef shapeDef = b2DefaultShapeDef();
			b2CreatePolygonShape(entity->bodyId, &shapeDef, &boxPolygon);
			entity->draw = DrawBoxEntity;
			entity->color = BROWN;
			boxIndex += 1;
		}
	}



	Entity* slingshotEntity = CreateEntity();
		b2BodyDef slingShotBodyDef = b2DefaultBodyDef();
		b2Vec2 slingShotExtent = { 10.0f, 60.0f };
		b2ShapeDef slingShotShapeDef = b2DefaultShapeDef();
		slingshotEntity->shape.rectangle.AABBExtent = slingShotExtent;
		slingShotBodyDef.position = (b2Pos){220.0f,ground.y - slingShotExtent.y};
		slingshotEntity->massType = MASS_STATIC;
		slingShotBodyDef.type = slingshotEntity->massType == MASS_STATIC ? b2_staticBody : b2_dynamicBody;

		slingshotEntity->bodyId = b2CreateBody(worldId, &slingShotBodyDef);
		slingshotEntity->isActive = true;
		slingshotEntity->color = BEIGE;
		slingshotEntity->draw = DrawBoxEntity;

		

		b2Polygon slingPolygon = b2MakeBox(slingShotExtent.x, slingShotExtent.y);
		b2CreatePolygonShape(slingshotEntity->bodyId, &slingShotShapeDef, &slingPolygon);


	Entity* circleBirdEntity = CreateEntity();
		b2BodyDef birdBodyDef = b2DefaultBodyDef();
		circleBirdEntity->massType = MASS_LIGHT;
		birdBodyDef.type = circleBirdEntity->massType == MASS_STATIC ? b2_staticBody : b2_dynamicBody;
		birdBodyDef.position = (b2Pos){ 220.0f, ground.y - slingShotExtent.y - 300.0f };
		birdBodyDef.gravityScale = DensityGravityScaleSetUp(circleBirdEntity->massType);
		circleBirdEntity->bodyId = b2CreateBody(worldId, &birdBodyDef);
		circleBirdEntity->draw = DrawCircleEntity;
		circleBirdEntity->color = RED;
		circleBirdEntity->shape.circle.radius = 25.0f;
		circleBirdEntity->isActive = true;

		b2ShapeDef birdShapeDef = b2DefaultShapeDef();
		
		birdShapeDef.density = DensityGravityScaleSetUp(circleBirdEntity->massType);
		b2Circle birdCircle = { 0 };
		birdCircle.radius = circleBirdEntity->shape.circle.radius;
		b2CreateCircleShape(circleBirdEntity->bodyId, &birdShapeDef, &birdCircle);
		









	bool pause = false;

	while (!WindowShouldClose())
	{
		if (IsKeyPressed(KEY_P))
		{
			pause = !pause;
		}

		if (pause == false)
		{
			float deltaTime = GetFrameTime();
			b2World_Step(worldId, deltaTime, 4);
		}

		BeginDrawing();
		ClearBackground(DARKGRAY);

		const char* message = "Angry Birbs";
		int fontSize = 36;
		int textWidth = MeasureText("Angry Birbs", fontSize);
		DrawText(message, (width - textWidth) / 2, 50, fontSize, LIGHTGRAY);

		for (int i = 0; i < entityCount; i++)
		{
			Entity* entity = entities[i];

			if (entity->draw != NULL && entity->isActive)
			{
				entity->draw(entity);
			}
		}



		C_Remove_If();
		EndDrawing();
	}
	while (entityCount > 0)
	{
		DestroyEntity(entities[entityCount - 1]);
	}

	b2DestroyWorld(worldId);

	
	UnloadTexture(groundTexture);
	UnloadTexture(boxTexture);

	CloseWindow();

	return 0;
}
